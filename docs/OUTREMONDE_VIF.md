[← Retour à L'Outremonde](OUTREMONDE.md)

# Le vif et les armures de l'Outremonde

**État** : concept validé par le joueur le 22 décembre 2026, avec ses quatre choix par défaut (section « Ce qui reste à décider » : les vifs se dépensent ; rien du vif ni de l'armure n'est perdu à la dernière vie ; des plaques qui tournent autour de Nova ; une armure par région, deux dans les Racines). Tout se passe dans l'Outremonde : la campagne, ses records et ses parties enregistrées ne changent pas. La première livraison, « Le vif et deux armures », est décrite avec ses règles exactes dans [OUTREMONDE.md](OUTREMONDE.md) ; la maquette montrée au joueur est gardée dans [media/outremonde_vif.html](media/outremonde_vif.html).

## En trois phrases

1. Je bats des créatures et je visite des salles : la barre monte, et chaque barre pleine me donne un **vif**.
2. Avec mes vifs, je forge et je répare mon **armure** : des plaques qui tournent autour de Nova, et chaque plaque prend un coup à la place d'un cœur.
3. Quand une plaque se brise, il se passe quelque chose de différent selon l'armure que je porte.

Le vif est un métal vivant, rose argenté. C'est lui qui fait bouger les créatures de l'Outremonde. Les créatures donnent des **points** ; les points remplissent la barre ; une barre pleine donne **un vif**. Le nombre affiché à côté de la barre est ta réserve de vifs : elle monte quand la barre se remplit, elle descend quand tu dépenses.

## Gagner de l'expérience

| Ce que tu fais | Points | Combien de fois |
|---|---|---|
| Battre une créature ordinaire | sa valeur, déjà écrite dans ses données : Radicelle 90, Bogue 120, Phyllie 130, Samarelle 150, Lumignon 170, Marcotte 190, Akène 200, Souchard 320 | à chaque fois, avec l'usure ci-dessous |
| Battre une espèce pour la première fois | +300 | une fois par espèce |
| Entrer dans une salle neuve | +100, sans combattre | une fois par salle |
| Battre un gardien | L'Aïeule-Racine 5 000, le Ver des conduits 6 000 | une seule fois |
| Réussir une salle paisible (« Pas un bruit », « Tenir bon »), quand ces salles existeront | +400, autant qu'un bon combat | une fois par salle |

**Qui a donné le coup ne compte pas.** Épée, pouvoir, bombe, lave, piège ou compagnon : les points sont pour Nova si la créature tombe dans sa salle ou dans une salle voisine qui la touche. Un tir envoyé depuis le seuil d'une porte paie donc aussi.

**Ce qui ne donne rien** : les petites radicelles appelées par L'Aïeule-Racine, une créature qui disparaît avec son maître, une créature apprivoisée, une créature qui se fait exploser toute seule.

**Rien à ramasser.** Le gain est compté au moment de la victoire. Des grains argentés volent ensuite vers Nova : c'est seulement pour les yeux. On ne perd jamais de points dans un trou.

**L'usure des espèces.** Une espèce trop battue se lasse :

- ses 3 premières victoires paient plein tarif ;
- les 3 suivantes paient la moitié ;
- ensuite, elle paie 1 point ;
- chaque salle neuve repose d'un cran les deux espèces les plus lassées ;
- toutes les vingt minutes de jeu, comme à chaque salle neuve, les deux espèces les plus lassées se reposent d'un cran.

Ce temps est compté par la partie (la pause l'arrête) et gardé dans la sauvegarde. « Recommencer » ne l'avance pas.

Tu le vois tout de suite : le « +90 » au bout de la barre est brillant au plein tarif, pâle à la moitié, gris à 1. La première fois, un message l'explique : « Cette espèce est lasse : elle rapporte moins. Explore des salles neuves pour la reposer. »

## La barre

**La courbe.** Les quatre premiers vifs coûtent moins cher. Ensuite, le prix ne bouge plus jamais.

| Vif numéro | Points pour l'obtenir | Total depuis le début |
|---|---|---|
| 1 | 200 | 200 |
| 2 | 300 | 500 |
| 3 | 400 | 900 |
| 4 | 500 | 1 400 |
| 5 | 600 | 2 000 |
| 10 | 600 | 5 000 |
| 20 | 600 | 11 000 |
| 30 | 600 | 17 000 |
| 100 | 600 | 59 000 |

- La toute première Radicelle donne 390 points : ton premier vif arrive à la première victoire.
- Le prix dépend des vifs **gagnés depuis le début**, pas de ceux qu'il te reste. Dépenser ne rend donc jamais les suivants plus chers ni moins chers.
- La réserve va jusqu'à 999. À 999, la barre reste pleine, la goutte devient dorée et un message dit une fois : « Réserve pleine : dépense un vif pour en gagner d'autres. » Les points gagnés pendant ce temps ne comptent pas. Le monde entier donne environ 1 900 vifs en 480 heures : en dépensant en route, on n'y arrive pas.

**Sa place** : en haut au centre, juste sous les vies, les éclats et la bourse. Cette bande est libre. La barre se place d'après le bloc du dessus, mesuré, et non à une position devinée.

- Écran de 1280 × 720 : environ x 500 à 780, y 58 à 82.
- Écran de 1600 × 900 : environ x 625 à 975, y 72 à 102.
- « Coffre ouvert ! » s'affiche plus bas (y 144 et 180) : rien ne se touche.
- La barre ne contient que des nombres et des dessins, aucun mot (les messages s'affichent ailleurs, à la place habituelle) : une autre langue ne peut pas la faire déborder.
- La largeur est réservée pour un nombre à trois chiffres et pour le plus grand gain (« +6 000 »).
- Elle suit le bloc du dessus si tu le déplaces, et le reste de l'écran l'évite. S'il n'y a plus la place, la barre se réduit à la goutte et aux plaques.

```
            [vie] x5    [éclats] ====----- 37/100    [bourse] 1 240
                 (12)  ı|ıl|ıı|l|ı|.............   [O][O][x]   +90
                   |          |                       |          |
          vifs en réserve   24 traits qui        2 plaques     dernier
                            s'allument        entières, 1 brisée  gain
```

Son dessin est à elle : une goutte rose argenté avec le nombre, puis 24 petits traits de hauteurs inégales qui s'allument un à un. Rien à voir avec la barre turquoise et lisse des éclats, ni avec l'énergie. Elle apparaît au premier point gagné.

## À quoi elle sert

Tout se fait depuis la pause, onglet « Sac », ligne « Armure », **près de n'importe quelle balise allumée**. Aucun long retour au Seuil. Loin d'une balise, on regarde tout, et le bouton dit pourquoi il attend.

| Usage | Prix | Pourquoi c'est amusant |
|---|---|---|
| **Forger sa première armure**, avec sa première plaque | 4 vifs | Vers la quatrième salle. Tu choisis déjà entre deux armures. |
| **Deuxième plaque** | 15 vifs, versés un par un | Chaque vif versé reste versé : « 6 / 15 ». On n'économise jamais des heures en tremblant. |
| **Troisième plaque**, la dernière | 40 vifs, versés un par un | Le grand objectif des premières régions. |
| **Réparer toutes les plaques** | 1 vif | La petite décision de tous les jours : réparer, ou verser ? |
| **Forger une autre armure** | 8 vifs pour la Ramure ou la Rancune ; pour les autres, 8 vifs, le plan et 6 matériaux de la région (l'Unisson : 30 vifs) | Une nouvelle façon de se battre à chaque région. |
| **Tremper une armure** : son effet devient plus fort | 50 vifs, versés un par un | On pousse son armure préférée. |
| **Agrafe** : un objet du sac qui répare une plaque en plein combat ; 3 au plus sur soi | 2 vifs | On se prépare avant un gardien ou un long détour. |
| **Teinte des plaques**, une par région | 10 vifs | Pour le plaisir de l'œil. |
| **Échanger** contre des éclats, sans limite | 1 vif = 10 éclats, qui ne comptent pas pour les vies | Un petit appoint, pour qu'aucun vif ne reste sans emploi. |

La **première fois** que tu touches une balise pendant une visite, elle répare aussi les plaques, gratuitement, comme elle soigne les cœurs. Une visite commence quand tu entres dans l'Outremonde, et recommence après une chute ou « Recommencer ».

## Les armures

**Les règles, les mêmes pour toutes**

- Une armure entière, une seule portée à la fois.
- Le nombre de plaques appartient à Nova, pas à l'armure : une armure neuve s'essaie tout de suite avec tes 1, 2 ou 3 plaques.
- Changer d'armure est gratuit près d'une balise. Cela ne répare rien.
- L'effet se déclenche **quand une plaque se brise**, une fois par coup, même si le coup en brise deux.
- Aucune armure ne change la course, le saut ni la chute. Les pics brisent une plaque comme un autre coup et repoussent Nova comme aujourd'hui : on ne peut pas s'en servir comme d'un passage. Aucune salle déjà livrée ne perd donc son sens.
- La lame garde 1 dégât pour toujours.
- Pousser, cacher, enliser, attirer ou éblouir ne marche que sur les créatures ordinaires, jamais sur les gardiens. C'est écrit sur la fiche.

| Armure | Région | Quand une plaque se brise | Une fois trempée | Comment l'obtenir |
|---|---|---|---|---|
| **La Ramure** | Racines | un souffle repousse les créatures à 3 tuiles | 5 tuiles, et elles restent étourdies 1 s | 4 vifs en premier choix, sinon 8 |
| **La Rancune** | Racines | la créature qui a frappé est marquée 8 s : bats-la, et la plaque revient. Contre un gardien : 8 coups portés pendant ces 8 s, une fois toutes les 20 s. Une créature appelée par un gardien n'est jamais marquée. Si un coup brise deux plaques, une seule revient | 12 s | 4 vifs en premier choix, sinon 8 |
| **L'Éclaircie** | Mer de nuages | un éclair frappe la créature qui a frappé : 2 dégâts, même à un gardien | — | plan, 6 Perles de rosée, 8 vifs |
| **La Croûte de sable** | Sables creux | la créature qui a frappé s'enlise 3 s : elle ne bouge plus et n'attaque plus (pas un gardien) | — | plan, 6 Verres des sables, 8 vifs |
| **Le Tison** | Forge noyée | une flaque de métal brûlant reste 4 s aux pieds de Nova (3 tuiles) : 1 dégât par seconde à chaque créature dedans | — | plan, 6 Ferrailles, 8 vifs |
| **La Chaudronne** | Conduits | un nuage de vapeur cache Nova 3 s : les créatures ordinaires la perdent de vue | — | plan, 6 Ferrailles, 8 vifs |
| **La Conque** | Lacs du dessous | les créatures à 5 tuiles vont deux fois moins vite 3 s, les tirs en vol autour de Nova aussi ; un gardien ne ralentit pas, ses tirs si | — | plan, 6 Bois flottés, 8 vifs |
| **Le Grand Ressort** | Cité des engrenages | Nova reprend 75 d'énergie d'un coup | — | plan, 6 Cristaux bruts, 8 vifs |
| **La Corolle** | Jardins à l'envers | 3 pétales filent vers les créatures les plus proches (8 tuiles), 1 dégât chacun | — | plan, 6 Soies, 8 vifs |
| **La Veilleuse** | Galeries de poussière | toute la salle s'éclaire et ses créatures ordinaires restent éblouies 2 s | — | plan, 6 Soies, 8 vifs |
| **Le Halo** | Archipel des lunes | les éclats de la plaque tournent 5 s autour de Nova : 1 dégât à chaque créature touchée, une fois par seconde | — | plan, 6 Pierres de lune, 8 vifs |
| **La Figure de proue** | Ciel des épaves | un reflet de Nova reste sur place 4 s et attire les créatures (le leurre du jeu) | — | plan, 6 Ferrailles, 8 vifs |
| **La Facette** | Cavernes de cristal | pendant 4 s, les tirs des créatures qui touchent Nova repartent vers leur tireur sans la blesser | — | plan, 6 Cristaux bruts, 8 vifs |
| **L'Unisson** | Cœur de l'Outremonde | porte à la fois l'effet de deux armures que tu possèdes, choisies avec « Lier » (ordre 53) | — | plan, 2 de chaque matériau, 30 vifs |

**2.244 (simulation 56), « Les armures des régions »** : les onze armures ci-dessus, livrées ensemble ; une armure dont la région n'est pas encore dans le monde n'apparaît pas dans le panneau (`Partie::armureMontree`). La trempe n'est pas encore là (aucune armure, la Ramure et la Rancune comprises). Le nom « La Lunule » est devenu **Le Halo** (une créature de l'Archipel s'appelle déjà Lunule) ; la Veilleuse va aux Galeries de poussière et la Mer de nuages reçoit L'Éclaircie. Code : `game/outremonde/Vif.cpp` (table `kArmures`, « the effects ») ; dessins : `tools/assetgen/outremonde_armures_regions.py` (plaques, effets) et `outremonde_vif.py` (icônes, rangées 5 à 16) ; plans et matériaux posés par `tools/levelgen/outremonde_armures_plans.py` ; tests « vif 27 » à « vif 30 ».

Le **plan** d'une armure attend dans un détour de sa région (une salle cachée, sinon sa salle la plus profonde), posé au sol, avec 4 piles de 2 de son matériau dans quatre autres salles de la région. Il s'apprend dès qu'on le prend et n'occupe pas le sac. Un plan peut se manquer : on y revient quand on veut. Les **matériaux** se trouvent dans les détours et les coffres, jamais sur les créatures.

**L'ordre des protections, toujours le même** : court instant sans danger après un coup, Bouclier, parade du compagnon, monture, plaque, cœurs, Plume du phénix. En selle, c'est donc la créature montée qui prend le coup avant la plaque. Un même point de dégât n'use jamais deux protections. Après un coup pris par une plaque, Nova recule et reste 1,5 s sans danger, comme aujourd'hui.

**La lave, l'acide et les liquides mortels ignorent l'armure.** Sa fiche le dit. Un liquide mortel tue d'un coup ; un bain de magma ou d'acide où l'on tient debout (`damage_zone`) brûle **un cœur, jamais une plaque**, et ne déclenche donc ni La Ramure ni La Rancune (2.198.0, test « vif 19 »). Les pics, les ronces et les lasers gardent la règle de tout coup : une plaque d'abord.

## Quand Nova tombe

- **Une vie perdue** : tu gardes tout. Tes vifs, ta barre commencée, ton armure, tes versements.
- **La dernière vie** : pareil. La moitié de la bourse et le sac au sol suffisent comme prix. Seuls les matériaux et les Agrafes, qui sont dans le sac, tombent avec lui ; ils attendent sans limite.
- **Les plaques brisées restent brisées** après une chute, comme après « Recommencer » ou en quittant. Les cœurs, eux, reviennent après une vie perdue, comme aujourd'hui. Une chute ne répare rien par elle-même, et la balise où tu reviens non plus. Les autres balises réparent de nouveau une fois, comme pour les cœurs.
- **La Plume du phénix** relève Nova avec 1 cœur, sans réparer les plaques.
- **Si tu n'as plus un seul vif** : une balise pas encore touchée pendant cette visite répare gratuitement, et tout reste faisable sans armure.

## Pourquoi tourner en rond ne rapporte pas

Le problème est réel : « Recommencer » ramène toutes les créatures, gratuitement et sans limite. Voici ce que cela donne.

- **Rester sur place s'éteint vite.** Battre 60 fois d'affilée le Souchard, la créature la plus payante des Racines, donne 1 794 points, première fois comprise. Au bout de 6 victoires, il ne vaut plus que 1 point.
- **Même en tournant sur toutes les espèces.** 48 victoires sur les 8 espèces, sans une seule salle neuve, donnent environ 10 vifs. Les 432 suivantes en donnent moins d'un, à part ce que le temps repose.
- **Les salles neuves rouvrent la source.** Une salle neuve donne 100 points tout de suite et repose deux espèces.
- **Le temps la rouvre aussi, mais lentement.** Ensuite, sans salle neuve, les créatures rapportent au mieux 2 à 3 vifs par heure (2,6 dans les Racines, 3,3 dans les Conduits), donc moins que l'exploration (4). La barre ne s'arrête jamais, et rester sur place n'est jamais le meilleur choix.
- **Explorer ne lasse presque rien.** Dans le calcul, un joueur qui avance touche le plein tarif à chaque victoire.
- **Rien ne l'exige.** Aucune porte, aucune région, aucun gardien, aucune salle du chemin principal ne demande un vif, une armure ou un matériau.

Limite honnête : un joueur têtu peut prendre une avance d'environ 10 à 12 vifs par région en tournant en rond, soit deux heures et demie à trois heures d'exploration. Ensuite, il retombe au rythme lent ci-dessus.

## L'équilibre

### Le calcul sur les Racines d'aujourd'hui

| Source | Points |
|---|---|
| 54 créatures ordinaires | 9 170 |
| 8 espèces nouvelles × 300 | 2 400 |
| 64 salles × 100 (hors Seuil) | 6 400 |
| L'Aïeule-Racine | 5 000 |
| **Total** | **22 970, soit 39 vifs** |

- Première plaque (4 vifs) : vers la **4e salle**, entre la 1re et la 9e selon les tirages.
- Deuxième plaque (4 + 15 = 19 vifs) : vers la **33e salle** sur 65 si l'on n'achète rien d'autre. C'est la moitié de la région.
- Troisième plaque (59 vifs en tout) : pas avant la région suivante, puisque les Racines d'aujourd'hui n'en donnent que 39.

### Le calcul sur les 12 régions et 500 heures

Hypothèses : 8,4 salles par heure (4 200 salles en 500 heures), autant de créatures par salle qu'aujourd'hui, 8 espèces et un gardien par région, valeurs moyennes des deux régions déjà dessinées. Les gardiens à venir valent 6 000.

| Après la région | Joueur qui voit tout : heures | Vifs gagnés | Joueur qui voit un tiers : heures | Vifs gagnés |
|---|---|---|---|---|
| Racines suspendues | 44 | 163 | 15 | 65 |
| Conduits | 86 | 339 | 29 | 132 |
| Sables creux | 131 | 518 | 44 | 200 |
| Forge noyée | 177 | 700 | 59 | 271 |
| Lacs du dessous | 221 | 878 | 74 | 333 |
| Cité des engrenages | 264 | 1 062 | 88 | 403 |
| Jardins à l'envers | 306 | 1 228 | 102 | 470 |
| Galeries de poussière | 347 | 1 384 | 115 | 532 |
| Archipel des lunes | 389 | 1 549 | 129 | 598 |
| Ciel des épaves | 433 | 1 728 | 144 | 660 |
| Cavernes de cristal | 475 | 1 884 | 158 | 728 |
| Cœur | 483 | 1 931 | 161 | 752 |

Le reste des 500 heures se passe au Seuil et dans la base. Le rythme est de **4 vifs par heure du début à la fin**, donc un achat possible tous les quarts d'heure, encore à l'heure 300.

**Ce que coûte tout le reste**

| Achat, une seule fois | Vifs |
|---|---|
| Les 3 plaques (4 + 15 + 40), première armure comprise | 59 |
| Les 11 autres armures (8 chacune) et l'Unisson (30) | 118 |
| Les 12 trempes (50 chacune) | 600 |
| Les 12 teintes (10 chacune) | 120 |
| **Tout** | **897** |

En comptant 2 vifs par heure pour réparer et faire des Agrafes :

- Le joueur qui voit tout gagne 1 931, use 966, achète tout pour 897 et garde environ 68 vifs.
- Le joueur qui voit un tiers gagne 752, use 322, et garde 430 vifs : les 3 plaques, toutes les armures dont il a trouvé le plan, puis environ 5 trempes. Il choisit, il ne manque de rien d'important.

**Reste-t-il toujours quelque chose à acheter ?** Pour le joueur qui voit tout, après la réparation et les Agrafes, voici ses vifs moins le prix de tout ce qui est ouvert jusque-là (moins : il lui en manque encore).

| Après la région | Vifs disponibles | Prix de tout ce qui est ouvert | Différence |
|---|---|---|---|
| Racines suspendues | 75 | 177 | −102 |
| Conduits | 167 | 245 | −78 |
| Sables creux | 256 | 313 | −57 |
| Forge noyée | 346 | 381 | −35 |
| Lacs du dessous | 436 | 449 | −13 |
| Cité des engrenages | 534 | 517 | +17 |
| Jardins à l'envers | 616 | 585 | +31 |
| Galeries de poussière | 690 | 653 | +37 |
| Archipel des lunes | 771 | 721 | +50 |
| Ciel des épaves | 862 | 789 | +73 |
| Cavernes de cristal | 934 | 857 | +77 |
| Cœur | 965 | 897 | +68 |

Jusqu'aux Lacs, ce qui est à vendre dépasse ses vifs. Ensuite il a une petite avance, et chaque région ouvre 68 vifs d'achats neufs : une armure, sa trempe et sa teinte.

**Ce que l'on peut encore vouloir** (joueur qui voit tout)

- **Heure 50** : finir la troisième plaque, forger la Chaudronne, commencer sa première trempe.
- **Heure 150** : le Tison, une ou deux trempes en cours, des Agrafes pour le Fondeur.
- **Heure 300** : la Corolle et la Veilleuse, tremper celles qu'on aime, les teintes.
- **Heure 450** : la Facette, les dernières trempes, les matériaux de l'Unisson. Ensuite, réparer, faire des Agrafes, et échanger ce qui reste.

### Exemple dans les Racines

Nova a 3 cœurs et la Rancune, 1 plaque. Une Radicelle la touche : la plaque se brise, les 3 cœurs restent, la Radicelle est marquée. Nova la bat en deux coups : la plaque revient. Si un Souchard frappe à 2 : la plaque prend 1, un cœur part, il en reste 2. Sans armure, il en resterait 1.

Avec la Ramure, même coup, autre réponse : tout le monde recule, et Nova souffle.

### Exemple dans une région tardive

Nova a 10 cœurs et 3 plaques : 13 coups ordinaires au lieu de 10, soit 30 % de plus. Contre un gardien qui frappe à 2 : 7 coups au lieu de 5. Avec 3 Agrafes en poche, 8. L'armure pardonne des erreurs, elle ne gagne pas le combat à ta place.

### Mini reste fragile

Mini est trop petite pour trois plaques : **une seule la suit**. La plaque prend 1 point du coup avant qu'il ne soit doublé. Les autres attendent que Nova reprenne sa taille ; si la plaque de Mini se brise, Mini n'en a plus d'autre avant la prochaine réparation (balise, Agrafe, ou plaque rendue par la Rancune), même si elle change de forme entre-temps. La barre assombrit alors les plaques qui ne la protègent pas, et le panneau « Armure » l'explique en une phrase.

| | Sans armure | Avec armure |
|---|---|---|
| Mini, 3 cœurs, coup ordinaire | tombe au 2e coup | tombe au 3e |
| Mini, 3 cœurs, gros coup de gardien | tombe au 1er | survit avec 1 cœur |
| Mini, 10 cœurs, coup ordinaire | tombe au 5e coup | tombe au 6e |
| Nova, 10 cœurs, 3 plaques, coup ordinaire | tombe au 10e coup | tombe au 13e |

L'armure sauve donc Mini une fois entre deux réparations. Le prix de la forme reste entier.

### Les autres règles

- **99 vies** : le vif n'achète jamais de vie, et les éclats échangés n'en donnent pas.
- **Gardiens** : 60 et 70 points de vie. Tous doivent se battre sans armure. Avant chaque livraison, le gardien et trois salles difficiles sont essayés sans armure, avec 1 plaque et avec le maximum possible.
- **Trop facile ?** Un seul réglage à toucher : le prix de la deuxième et de la troisième plaque.

## Ce que l'on voit

**Sur Nova.** Une à trois plaques tournent lentement à hauteur du buste, tantôt devant, tantôt derrière. Trois plaques visibles, trois coups pris. Elles suivent la taille de Nova, donc elles marchent avec toutes ses formes, même celles qui n'existent pas encore. La tenue que tu as choisie reste visible. La couronne des 99 vies garde sa place au-dessus de la tête. Les plaques se cachent dans un tuyau, pendant une transformation et après une chute.

**Dans la pause.** La ligne « Armure » de l'onglet « Sac » ouvre un panneau : Nova en grand avec ses plaques, la liste de tes armures, une phrase d'effet, le prix et ce qui manque. Une armure dont la région n'existe pas encore n'apparaît pas du tout. Tout marche au clavier, à la manette et à la souris.

**Les dessins à faire**

| Livraison | Planches | Images |
|---|---|---|
| Première : vif (grains, goutte, anneau) | 1 | 24 |
| Première : Ramure et Rancune (plaque qui flotte et se brise, en grand et en petit pour Mini ; effet) | 2 | 72 |
| Première : 2 rangées d'icônes | dans la planche des icônes | 16 |
| **Première livraison** | **3 planches** | **112** |
| Chaque armure suivante | 1 et 1 rangée d'icône | 44 |
| Agrafe | 1 rangée d'icône | 8 |
| Plan d'armure (le même pour toutes, avec la couleur de la région) | 1 rangée d'icône | 8 |
| **Tout le concept, 13 armures** | **14 planches, 15 rangées d'icônes** | **environ 610** |

Tout sort des générateurs du projet, avec la version agrandie pour le site. Les teintes et la goutte dorée ne coûtent aucun dessin : ce sont des couleurs posées par le jeu. Le grand portrait réutilise Nova et les plaques, simplement agrandies.

**Une vraie cuirasse dessinée sur le corps de Nova** coûterait 300 images par armure rien que pour Nova et Mini : 3 900 pour les treize, sans compter les sept autres formes, à dessiner à la main. Et elle cacherait la tenue choisie. Limite honnête du concept : on voit une protection vivante autour de Nova, pas un costume sur elle.

## Les liens avec le reste

- **Base** : l'Établi ouvrira le même panneau que les balises. Le vif échangé donne un petit appoint en éclats.
- **Boutique** : l'Épicerie ne vend ni vif, ni armure, ni Agrafe. La Forge d'Ardoise, prévue plus tard, ouvrira elle aussi ce panneau au lieu de devenir un second système.
- **Matériaux** : les cinq prévus suffisent. Il faut les poser dans plus de régions : Ferraille dans les Conduits, Pierre de lune dans les Sables, Soie dans les Jardins, Cristal brut dans les Cavernes. Chaque région en contient au moins le double du nécessaire.
- **Écran du bestiaire** : la liste des espèces battues, gardée pour la première fois et pour l'usure, est la donnée dont il a besoin. La fiche dira « rencontrée », « battue » et si l'espèce est lasse.
- **Formes** : l'armure les suit toutes ; Mini n'a qu'une plaque.
- **Compagnons** : leurs victoires donnent leurs points à Nova. Leur niveau à eux vient des friandises. Deux mots, deux dessins.
- **À plusieurs** : l'Outremonde se joue seul aujourd'hui, et le vif aussi. S'il s'ouvre un jour à plusieurs, chaque joueur présent dans la salle recevra les points entiers et gardera sa barre et son armure dans sa propre sauvegarde.
- **Sauvegarde** : une partie à elle dans le fichier de l'Outremonde. Elle garde les points gagnés (10 millions au plus), les vifs dépensés (jamais plus que les vifs gagnés), les plaques entières et brisées, si la plaque de Mini est déjà brisée, les armures, celle qui est portée, les versements, les teintes, les espèces et leur usure (0 à 6), le temps écoulé vers le prochain repos (moins de vingt minutes), et les salles et gardiens déjà payés. Chaque nombre hors limites est ramené dans ses bornes. Une sauvegarde sans vif commence à zéro, puis ses salles et sa gardienne sont payées une fois. La valeur de chaque espèce est figée à sa livraison : un réglage ne te fera jamais reculer.
- **Ceux qui jouent déjà** : les salles déjà visitées et L'Aïeule-Racine déjà battue sont payées une fois. Un joueur qui a tout vu commence avec 20 vifs : ses deux premières plaques (19), tout de suite. Ses 48 premières victoires, au tarif des espèces neuves, lui en donnent environ 14 de plus ; ensuite, la barre avance de 2 à 3 vifs par heure au mieux, jusqu'aux prochaines salles.
- **Choix pendant la partie** : forger, porter, verser, réparer et échanger passent par les ordres du jeu, dans les numéros libres à partir de 48. Le monde vérifie chaque ordre : la balise, le prix, ce que tu possèdes. Aucune touche nouvelle.

## Les livraisons

1. **Le vif et deux armures** : les gains, l'usure, la barre, la Ramure et la Rancune, les trois plaques, la réparation, le panneau dans le « Sac », la sauvegarde, l'anglais. Tout se joue dans les Racines telles qu'elles sont. Rien à refaire dans les salles, aucune dépendance à la base, aux compagnons ni aux matériaux.
2. **Préparer et pousser** : les Agrafes, les trempes, la teinte des Racines, l'échange contre des éclats.
3. **Les Conduits** : leurs salles, la ferraille et le plan dans les détours, la Chaudronne et la teinte des Conduits.
4. **Avec la base et l'écran du bestiaire** : l'Établi ouvre le panneau ; la fiche des espèces montre l'usure.
5. **Ensuite, une armure par région**, livrée avec elle et jamais annoncée avant. L'Unisson vient avec le Cœur.

La première livraison vérifie toute seule : le calcul des vifs, l'usure et son repos toutes les vingt minutes, une créature battue dans la salle voisine depuis le seuil, la réserve pleine à 999, les coups sur les plaques (Mini comprise), les pics et les contacts, les fichiers de sauvegarde abîmés ou truqués, les créatures appelées qui ne paient rien, et la campagne qui n'a pas bougé.

## Ce qui reste à décider

1. **Les vifs se dépensent-ils ?** Sans réponse : oui, le nombre descend quand on achète. Autre choix : il ne descend jamais et débloque des choses tout seul ; plus simple, mais la barre ne sert plus à rien une fois les paliers atteints.
2. **Que perd-on à la dernière vie ?** Sans réponse : rien du vif ni de l'armure. Autre choix : la barre commencée tombe avec le sac et se reprend avec lui.
3. **Comment voit-on l'armure ?** Sans réponse : des plaques qui tournent autour de Nova, dans toutes ses formes. Autre choix : une cuirasse dessinée sur elle, 300 images par armure pour Nova et Mini seulement.
4. **Combien d'armures ?** Sans réponse : une par région, deux dans les Racines, treize en tout. Autre choix : six en tout ; deux fois moins de dessins et de réglages, mais des régions sans nouveauté.

## Les risques

- **Les Racines trop faciles.** Une plaque sur 3 cœurs, c'est déjà beaucoup. À essayer dès la première livraison ; les prix des plaques sont le réglage.
- **La Rancune trop forte.** Un bon joueur récupère souvent sa plaque. On peut raccourcir les 8 secondes.
- **Douze effets à régler.** C'est le vrai coût, plus que les dessins. Ils arrivent un par un, et l'on peut s'arrêter après n'importe lequel.
- **Savoir qui a frappé.** La Rancune et la Croûte de sable demandent au jeu de retenir l'auteur du coup, ce qu'il ne transmet pas encore. Un pic ou un tir sans auteur connu ne marque personne : la Rancune et la Croûte de sable n'ont alors aucun effet ; les autres armures se déclenchent.
- **« Recommencer » rend aussi les autres balises neuves.** On peut donc aller se faire réparer plus loin sans payer, une fois par balise, comme pour les cœurs aujourd'hui. Laissé tel quel.
- **L'usure peut surprendre** après plusieurs chutes au même endroit : six passages paient, les suivants presque plus. Le message et la couleur du gain doivent être clairs.
- **Un monde entièrement visité.** La barre avance moins vite, mais elle ne s'arrête jamais.
- **Trop de vifs d'avance** pour le joueur qui voit tout, à partir de la Cité. Le réglage est le prix des trempes.
- **Les calculs viennent d'une seule région construite.** Les prix sont à revoir à chaque région, sans jamais retirer un vif gagné.
- **Près de Nova, il y aura du monde** : plaques, compagnon, couronne. Les plaques restent petites et à hauteur du buste.
- **Les places à l'écran sont calculées**, pas encore vues en jeu.

## Décisions prises à la construction de la première livraison

Là où ce concept se taisait, la première livraison a tranché ainsi (à revoir en jeu si l'une gêne) :

1. « 3 tuiles », pour La Ramure, c'est à la fois sa portée et la distance où les créatures s'arrêtent, Souchard compris, avec au moins une tuile de recul : celles du bord finissent jusqu'à 4 tuiles.
2. Contre un gardien, La Rancune compte un geste pour un coup, même s'il touche plusieurs fois.
3. Une créature battue dans une salle qui ne touche celle de Nova que par un coin paie aussi.
4. Un avis, donné une seule fois, dit quand la première armure peut être forgée et où le faire. Comme les deux autres avis donnés une seule fois (espèce lasse, réserve pleine), il attend que les messages soient visibles.
5. En anglais : le vif est « quicksilver », La Ramure « The Bough », La Rancune « The Grudge ».
6. La Ramure de base arrête un court instant les créatures qu'elle repousse (le temps du recul) ; c'est écrit sur sa fiche.
7. La balise du Seuil ne répare pas l'armure quand la visite commence au Seuil (dernière vie, Pierre de retour, « Recommencer » sans balise).
8. Les icônes des deux armures sont dans la planche neuve `ui/outremonde_vif.png` ; aucune planche existante n'est modifiée.
9. La Rancune ne marque qu'une créature à la fois : la dernière qui a brisé une plaque. Si c'est la même, sa marque continue : les coups déjà comptés contre un gardien restent, et les 8 s repartent ; c'est écrit sur sa fiche (« une seule à la fois, la dernière »).

---

[← Retour à L'Outremonde](OUTREMONDE.md)
