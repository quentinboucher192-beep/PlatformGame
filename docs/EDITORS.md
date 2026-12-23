[← Retour à l'accueil (README)](../README.md)

# Guide des éditeurs

Les deux éditeurs sont dans l'**ATELIER** (menu *En ligne*), ou directement :
`CosmicPlatformer --editor [id_du_niveau]` et `CosmicPlatformer --enemy-editor`.
Ils se pilotent à la souris et au clavier ; les menus et boîtes de dialogue sont aussi
navigables à la manette.

Les créations sont enregistrées dans le dossier utilisateur (`levels/`, `enemies/`).
Les contenus officiels et importés sont protégés : les ouvrir dans un éditeur crée une
copie modifiable, l'original n'est jamais écrasé.

**Entités natives** : les ennemis, boss, pouvoirs, effets et graphismes livrés avec le jeu
sont ceux de la campagne. Ils sont utilisables dans tous vos niveaux mais jamais modifiables :

* dans l'éditeur d'ennemis (EN LIGNE › ATELIER), une entité native est en **lecture seule**
  (2.46) : tous ses réglages sont affichés mais rien ne se modifie, ne s'enregistre ni ne se
  supprime, pas même le rythme de ses images ; l'arène de test reste utilisable, et
  *Dupliquer pour modifier* crée votre copie, que vous modifiez librement. Seul un compte admin
  modifie une entité native, dans ADMINISTRATION › Ennemis
  ([online/ENEMY_REVISIONS.md](online/ENEMY_REVISIONS.md)) ;
* un fichier du dossier utilisateur qui reprend l'identifiant d'une entité native est ignoré
  au chargement, et un fichier graphique ou sonore du dossier utilisateur ou d'un package ne
  remplace jamais un fichier de l'installation (il peut seulement en ajouter de nouveaux) ;
* un package `.cplanet` dont un ennemi ou un pouvoir diffère d'une entité native de même
  identifiant l'installe toujours sous un nouvel identifiant, même avec l'option *Remplacer*.

La campagne et les records restent ainsi identiques pour tous les joueurs.

## Interface des éditeurs

Les éditeurs se présentent comme un petit logiciel (`editors/shared/EditorShell.h`,
`editors/shared/EditorExplorer.h`, tests : `tests/test_editor_shell.cpp`) :

* **Barre de menus** – chaque menu déroule ses commandes avec leur raccourci aligné à droite ;
  une commande impossible à ce moment est grisée. Souris ; clavier : **F10** ou **Alt** seul
  ouvre la barre, les flèches passent d'un menu et d'une commande à l'autre, Entrée choisit,
  Échap ferme ; manette : les titres se rejoignent comme tout bouton, A ouvre et choisit, B ferme.
* **Onglets** – un document par onglet, avec son nom (raccourci par « … » s'il est trop long),
  « ● » tant qu'il a des modifications non enregistrées et « × » pour le fermer (clic molette
  aussi). Ctrl+Tab / Ctrl+Maj+Tab passent à l'onglet suivant / précédent, Ctrl+W ferme ; quand
  ils ne tiennent pas tous, des flèches font défiler la rangée.
* **Explorateur** – une arborescence : sections, puis vos **dossiers** (imbriqués), puis les
  éléments, chacun avec sa vignette ou son pictogramme et une seconde ligne d'informations.
  Le filtre ignore accents et majuscules ; l'état ouvert / fermé des dossiers est gardé.
  Double-clic, Entrée ou A ouvre ; clic droit, touche Menu, Maj+F10 ou Y ouvre le menu
  contextuel ; **F2** renomme sur place ; glisser un élément sur un dossier l'y range, et
  *Déplacer vers…* fait de même au clavier et à la manette. Les dossiers sont **virtuels** :
  ils sont rangés dans `editor/explorer.json` du dossier utilisateur (relu sans jamais lui faire
  confiance, écrit hors du fil principal) et ne déplacent jamais un fichier sur le disque.
  Supprimer un dossier non vide demande confirmation ; ce qu'il contient remonte d'un niveau.
* **Panneaux** – les poignées entre les colonnes (et entre deux panneaux superposés) se
  glissent à la souris, ou se rejoignent puis se règlent aux flèches ; les tailles ont un
  minimum et sont gardées dans `editor/layout.json`. Le menu *Affichage* montre ou cache les
  panneaux et *Réinitialiser la disposition* rend celle d'origine.
* **Palette de commandes** (Ctrl+Maj+P) – toutes les commandes des menus, et les fichiers,
  trouvées en tapant quelques lettres (sans accents ni majuscules).
* **Barre d'état** – en bas, ce qui concerne le document affiché.

## Éditeur de niveaux

<p align="center"><img src="media/level_editor.png" width="820" alt="Éditeur de niveaux : Les Ruines Suspendues, la bibliothèque d'objets et les calques"></p>

### Interface

* **Niveaux de la campagne et niveaux importés : lecture seule.** On peut les ouvrir, les
  explorer et les tester ; toute modification est refusée et un bandeau propose
  **Dupliquer pour modifier** : la copie (`<id>_copie`, révision 1, auteur = votre
  pseudonyme si vous êtes connecté, `duplicatedFrom` dans les métadonnées) devient un de vos
  niveaux, modifiable et enregistrable.
* **Barre de menus** (voir *Interface des éditeurs*) ; chaque commande appelle la fonction de
  l'éditeur et affiche son vrai raccourci (ceux de Paramètres › Contrôles compris) :
  * *Fichier* – Nouveau niveau (Ctrl+N), Ouvrir… (Ctrl+O : le filtre de l'explorateur),
    Enregistrer (Ctrl+S ; *Publier la révision…* pour une révision de la campagne), Tout
    enregistrer (Ctrl+Maj+S), Enregistrer une copie (*Dupliquer pour modifier* en lecture
    seule), Restaurer la sauvegarde automatique, Capturer la vignette, Afficher dans le dossier,
    Fermer l'onglet (Ctrl+W), Quitter l'éditeur ;
  * *Édition* – Annuler, Rétablir, Couper, Copier, Coller, Dupliquer, Supprimer, Tout
    sélectionner, Désélectionner, Grouper, Dégrouper, *Aligner et répartir…*, Tourner,
    Retourner, outils Sélection et Main ;
  * *Affichage* – panneaux Explorateur, Structure, Bibliothèque, Propriétés, Carte ; Grille,
    Aimanter, surcouches Liens, Zones, Collisions ; Zoom avant / arrière, Zoom 100 %, *Tout le
    niveau* ; palette de commandes ; *Réinitialiser la disposition* ;
  * *Niveau* – Paramètres du niveau…, Événements…, Cinématiques…, Touches des pouvoirs…, Aperçu
    du cycle, Vérifier le niveau ;
  * *Tester* – depuis le début (F5), depuis la vue (Maj+F5), depuis la sélection ;
  * *Aide* – raccourcis et aide (F1), Guide des pouvoirs, palette de commandes.
* **Barre d'outils**, à droite des menus : Annuler, Rétablir, outils Sélection et Main, puis
  *Publier…* (révision de la campagne) et *Tester (F5)* ; en édition en direct, la discussion et
  les membres présents.
* **Onglets** – jusqu'à **8 niveaux ouverts**. Chacun garde tout son état : niveau,
  historique, sélection, caméra, calque actif, modifications non enregistrées, lecture seule,
  provenance, dernier enregistrement ; la vue est reconstruite pour l'onglet affiché. *Ouvrir*
  remplace l'onglet affiché s'il n'a aucune modification, sinon le niveau s'ouvre dans un nouvel
  onglet (*Ouvrir dans un nouvel onglet* : toujours). Fermer un onglet modifié demande
  *Enregistrer* / *Ne pas enregistrer* (les modifications restent dans la sauvegarde
  automatique) / *Annuler* ; quitter l'éditeur liste les niveaux modifiés et propose *Tout
  enregistrer et quitter*, *Quitter sans enregistrer* ou *Annuler*. L'édition en direct et la
  révision d'un niveau de la campagne (ADMINISTRATION › Campagne) restent à un seul document :
  pas d'onglets ni d'explorateur, *Nouveau* et *Ouvrir* y sont grisés.
* **Explorateur des fichiers** (colonne de gauche, au-dessus de la structure, une poignée entre
  les deux) :
  * *Mes niveaux* – vos niveaux, rangés dans vos dossiers (*Nouveau dossier*, renommer,
    supprimer) ; seconde ligne : planète et date de modification ;
  * *Campagne* – par planète, dans l'ordre du jeu, en lecture seule ;
  * *Importés* – par package, en lecture seule ;
  * *Récents* – les derniers niveaux ouverts ;
  * *Corbeille* – les niveaux supprimés (fichiers déplacés dans `levels/trash/`, avec leur
    vignette) : *Restaurer* (sous un nouvel identifiant si l'ancien est repris), *Supprimer
    définitivement…*, *Vider la corbeille…*.

  Chaque ligne montre la vignette `<id>.thumb.png` quand elle existe (lue hors du fil principal,
  gardée en mémoire). Sous l'arbre, la fiche de l'élément choisi : grande vignette, nom,
  identifiant, provenance et planète, date de modification et nombre d'objets (lu hors du fil
  principal). Menu contextuel : Ouvrir, Ouvrir dans un nouvel onglet, Renommer (le nom affiché ;
  F2), Dupliquer, Déplacer vers…, Supprimer… (vos niveaux seulement : vers la corbeille), Nouveau
  niveau ici…, Nouveau dossier, Afficher dans le dossier ; un niveau en lecture seule n'offre que
  ce qui est permis (*Dupliquer pour modifier*). **Ctrl+O** donne le filtre.
* **Structure** (sous l'explorateur ; seule dans la colonne pour l'édition en direct et une
  révision de la campagne) :
  * *Structure* – les calques en arbre avec leurs objets, **par calque** ou **par type**, avec
    **filtre** (identifiant, type, ennemi, groupe) ; visibilité et verrou de chaque calque ;
    clic : sélection et cadrage, Maj+clic : ajout. Dessous, *Calque actif* (replié au départ,
    un clic l'ouvre) : renommage, devant le joueur, nouveau calque, suppression, déplacement de
    la sélection vers ce calque.
  * *Historique* – toutes les étapes de l'historique (annuler / rétablir) : un clic revient
    directement à une étape.
  * *Vérifier* – contrôles immédiats (départ, sortie, points de passage, objets hors
    limites, ennemis introuvables, références de leviers / récepteurs / arènes / événements
    vers des objets inexistants, plateformes mobiles immobiles) puis, sur un fil de travail,
    le **détecteur de raccourcis** (sortie atteignable, points de passage contournables) et
    la **note de difficulté** calculée ; un clic sur un problème sélectionne l'objet.
* **Vue centrale** – le niveau rendu avec le moteur du jeu (parallaxe, terrain, éclairage),
  et la **carte** (M) : tout le niveau en miniature (terrain, dangers, ennemis, boss,
  départ, sortie, points de passage, sélection), le cadre de la vue ; clic ou glisser pour
  s'y rendre.
* **Panneau droit** – la **BIBLIOTHÈQUE** (catégories, **recherche** sans accents ni majuscules, dans toutes les catégories à la fois,
  **vignettes** : texture de l'objet, première image de l'animation de l'ennemi, sprite du
  décor ; 2.189 : un objet sans image à lui (brique, blocs à frapper, caisse, canon, circuit, plateformes en
  tuiles…) est dessiné une fois par le moteur du jeu, seul, comme la vue le montre — deux par image, hors du
  dessin de l'image — et une zone invisible en jeu (déclencheur, caméra, courant…) l'est comme la vue la marque,
  entière, de sa couleur ; Nova pour le départ ; la fiche du clic droit reprend la même image, comme, en 2.190, chaque
  objet de la liste Structure et l'aperçu de pose sous le curseur ; variantes prêtes à l'emploi : matériaux, barrières de pouvoir, liquides…). Un clic
  choisit l'élément (chaque clic dans la vue en pose un) ; **glisser un élément sur la vue**
  (2.181) le pose à l'endroit lâché, à sa taille par défaut, sélectionné, et rend l'outil
  Sélection. Un **clic droit** sur un élément (ou la touche Menu, Maj+F10, Y à la manette)
  ouvre sa **fiche** (2.183) : ce qu'il fait, sa taille, ses réglages et un exemple réel tiré
  de la campagne ; « Voir l'exemple » ouvre ce niveau dans un onglet, l'objet sélectionné et
  cadré ; « Placer » le choisit. Un clic droit sur la vue ouvre le menu de l'objet visé
  (couper, copier, coller ici, dupliquer, tester d'ici…) ; sur une plateforme mobile (2.187),
  « Ajouter un arrêt ici » prolonge son trajet jusqu'au point visé et « Retirer le dernier arrêt »
  l'efface (« Circuit fermé » la fait tourner en boucle) ; sélectionnée, son trajet s'affiche et
  chaque arrêt (carré orange) se déplace à la souris, comme l'arrivée d'une bulle porteuse ou la fin de course des ronces
  envahissantes (2.188) ; chaque cran d'un échappement aussi, pour régler la longueur de son pas,
  et le bout de la descente d'un flocon porteur, d'une pierre à rebours ou d'une page suspendue, ou de la montée
  d'une marée ; une bombe, une
  lumière, un bourgeon, un sablier gelé ou une mini-planète sélectionnés montrent leur portée en cercle orange
  (2.188), sa poignée à droite se tire pour régler le rayon (la valeur s'affiche près du curseur), et la pointe d'une
  aiguille d'horloge se tire pour régler sa longueur et son angle de départ, comme le bout du tir d'un
  canon pour régler sa direction (la plus proche des cinq) et sa portée ; un accélérateur, un courant,
  une tyrolienne, un tuyau ou une lave montante montrent leur sens par une flèche orange qui se tire pour le changer ; la barre d'état
  dit « Glisser la poignée » dès que la souris en survole une ; « Tester › Depuis la vue… » fait
  d'abord placer Nova. Puis
  l'**ENTITÉ** : propriétés de l'objet sélectionné (position, taille, rotation,
  miroir, calque et propriétés propres au type) et **Tester ici** (partie lancée depuis cet
  objet) ; pour une sélection multiple : **aligner** (gauche, centre, droite, haut, centre,
  bas), **répartir** à intervalles égaux (horizontalement, verticalement), **grouper /
  dégrouper** (un clic sur un objet groupé sélectionne tout le groupe, Alt+clic l'objet
  seul), supprimer, dupliquer.
* **Bibliothèque : dossiers** – dans la BIBLIOTHÈQUE (colonne de droite), les longues catégories rangent leurs
  éléments en **dossiers** : *Jeu* par sorte d'objet (Gameplay, Interactifs, Lumières & effets), *Ennemis* par
  famille (Créature terrestre, Robot, Créature volante…, puis Boss), *Décors* par monde (Sylvanox, Pyralis,
  Glacior, Les Confins, L'Horloger, Asterion), *Favoris* par catégorie ; les autres catégories, courtes, restent
  à plat. Chaque dossier a son en-tête (▸ fermé, ▾ ouvert, son nom, son nombre d'éléments), qui l'ouvre ou le
  ferme d'un clic, avec Entrée ou A à la manette (il se rejoint au clavier et à la manette comme les lignes) ;
  dedans, les éléments sont dans l'ordre alphabétique. Une recherche montre ouverts tous les dossiers qui ont un
  résultat (elle ne cache jamais rien), un dossier vide n'est pas affiché, un élément choisi ailleurs ouvre son
  dossier. L'état des dossiers est gardé d'une session à l'autre, liste par liste, dans `editor/folders.json`
  (à côté des favoris, `editor/favorites.json`) ; un fichier illisible ou faux les rouvre tous. Les mêmes
  dossiers rangent la liste de l'éditeur d'ennemis et celle d'ADMINISTRATION › Ennemis (code :
  `ui/widgets/FolderList.*`, test : `tests/test_folder_list.cpp`).
* **Horlogerie (simulation 23)** – la catégorie de la bibliothèque (la huitième des neuf : Plateformes,
  Terrain, Pièges, Jeu, Zones, Ennemis, Décors, Horlogerie, Favoris) range les dix-huit mécanismes de
  l'Échappement (engrenage, balancier, échappement, remontoir, champ temporel, liane éclair, bourgeon,
  ronces, flocon porteur, sablier gelé, boucle, écho de Nova, plaque de pression, pierre à rebours,
  gravats montants, seconde suspendue et ses pages, aiguille, horloge des heures ;
  [format](LEVEL_FORMAT.md#horlogerie-simulation-23)). Chaque propriété se règle dans le panneau
  (cycle, phase, vitesse, rayons, liens `id`, monde de la montre pour les couleurs). Les **liaisons**
  sont dessinées (surcouche *Liens*), chacune de sa couleur : remontoir → mécanismes entraînés,
  plaque → cibles, boucle → écho, horloge → cibles avec leurs heures écrites sur la flèche, roue
  menée → roue qui la mène.
* **Aperçu du cycle** – dès que le niveau contient un mécanisme d'horlogerie, un bouton *Aperçu du
  cycle* apparaît en bas à gauche de la vue (ou T). Ouvert, son panneau montre l'instant choisi et
  ses commandes : −1 s, −0,1 s, *Lecture* / *Pause*, +0,1 s, +1 s et un curseur de temps (souris,
  clavier : T, K, J / L, Maj pour une seconde ; manette : chaque commande se rejoint comme tout bouton
  de l'interface). La vue montre alors où sera chaque mécanisme à cet instant après le réveil de sa
  zone, sans que personne n'y touche : la même arithmétique que le jeu (engrenages, balanciers,
  crans, lianes, flocons, gravats, pages, aiguilles, heures et les portes qu'elles ouvrent…) ; ce qui
  attend Nova (bourgeon, ronces, pierre à rebours à l'approche, remontoir, sablier) est montré
  comme si elle le déclenchait au début, et un mécanisme entraîné par un remontoir suit son ressort.
  Le curseur couvre le plus long cycle du niveau (deux fois, de 10 s à 2 min). *Fermer* rend la
  vue telle que le niveau place tout. Le panneau se tient à côté de la carte (au-dessus quand la
  place manque) ; ses textes sont mesurés (tests/test_clockwork_editor.cpp).
* **Barre d'état** – position du pointeur dans le niveau (et sa tuile), zoom, nombre d'objets,
  de sélectionnés, calque actif, avertissements (un clic les montre) et l'état de
  l'enregistrement : « Enregistré à 23:41 » (un autre jour : « Enregistré le … ») ou
  « Modifications non enregistrées ».
* **Vignette** (*Fichier* → *Capturer la vignette*) : la vue actuelle de l'éditeur devient
  l'image du niveau (`<id>.thumb.png` à côté du fichier, point de vue gardé dans
  `metadata.thumbnailFocus`).

### Raccourcis

| Action | Raccourci |
|---|---|
| Sélectionner / placer | Clic gauche (2.190 : l'élément choisi dans la bibliothèque se voit sous le curseur, à sa taille et à la place où il sera posé, avec son image ; un type tracé au rectangle garde sa petite marque) |
| Sélection multiple | Maj + clic, ou rectangle tracé dans le vide |
| Déplacer | Glisser un objet sélectionné (aimanté à la grille ; 2.189 : à moins de 8 pixels d'un bord ou du centre d'un objet voisin, il s'y colle et une ligne rose montre l'alignement ; le terrain reste sur sa grille ; sa position s'affiche près du curseur ; 2.190 : l'écart jusqu'à l'objet le plus proche de chaque côté, en face de lui, se lit en pixels sur un trait orange — la longueur d'un saut —, son nombre caché quand le trait est trop court ou qu'il couvrirait une autre étiquette) |
| Déplacer une copie | Alt + glisser (l'original reste ; un groupe copié devient un nouveau groupe, comme avec Ctrl+D) |
| Redimensionner | Poignées de l'objet |
| Créer terrain, liquide, zone | Tracer un rectangle avec l'outil choisi |
| Déplacer la vue | Clic droit, molette enfoncée, Espace + glisser, ZQSD / WASD / flèches (Maj : plus vite). Les flèches vont là où est le clavier : à la vue quand la souris est dessus ; sur un bouton atteint au clavier ou à la croix de la manette elles vont de bouton en bouton, et Échap les rend d'abord à la vue (la sélection reste), puis désélectionne, puis les rend aux panneaux ; pendant « Depuis la vue… » sans souris elles déplacent toujours la vue ; quand l'explorateur tient le clavier, les flèches parcourent son arbre (elles ne déplacent pas la vue) et ZQSD / WASD déplacent la vue sans changer de ligne |
| Zoom | Molette (Origine : 100 %) |
| Décaler la sélection | Alt + flèches (d'un pas de la grille ; la vue ne bouge pas) |
| Annuler / Rétablir | Ctrl+Z / Ctrl+Y ou Ctrl+Maj+Z (pendant un glisser, Ctrl+Z ou Échap abandonne le geste) |
| Couper / Copier / Coller / Dupliquer / Tout sélectionner | Ctrl+X / Ctrl+C / Ctrl+V / Ctrl+D / Ctrl+A (coller : sous la souris quand elle est sur la vue, sinon au centre de la vue) |
| Supprimer | Suppr ou Retour arrière (dans l'explorateur : l'élément choisi) |
| Arrêter de poser, désélectionner | Échap |
| Poser sans souris | Entrée (A à la manette) sur un élément de la bibliothèque : posé au centre de la vue (la croix), sélectionné |
| Manette | Stick gauche ou croix : d'un bouton à l'autre ; A : choisir ; B : annuler, désélectionner, puis menu *Fichier* ; Y : menu de l'élément ; stick droit : déplacer la vue ; gâchettes : zoom ; pendant une saisie, A ou B la termine |
| Rotation | R / Maj+R (pas de 15°) |
| Miroir | F |
| Aimanter à la grille | G |
| Outils Sélection / Main | V / H |
| Nouveau niveau / Ouvrir (filtre de l'explorateur) | Ctrl+N / Ctrl+O |
| Enregistrer / Tout enregistrer | Ctrl+S (ou le bouton *Enregistrer* de la barre d'outils) / Ctrl+Maj+S |
| Onglet suivant / précédent / fermer | Ctrl+Tab / Ctrl+Maj+Tab / Ctrl+W (ou clic molette sur l'onglet) |
| Barre de menus | F10 ou Alt |
| Menu contextuel (explorateur) | Clic droit, touche Menu, Maj+F10 ; manette : Y |
| Renommer (explorateur) | F2 |
| Palette de commandes | Ctrl+Maj+P |
| Tester depuis le départ / depuis la vue | F5 / Maj+F5 |
| Grouper / dégrouper | Ctrl+G / Ctrl+Maj+G |
| Carte | M |
| Aperçu du cycle (Horlogerie) : ouvrir / fermer, lecture / pause, reculer / avancer (Maj : 1 s) | T, K, J / L |
| Aide | F1 |

### Paramètres du niveau (menu *Niveau*)

Nom, description, planète, auteur, difficulté, musiques (niveau, boss, ambiance), couleur
d'ambiance et de fond, limites, altitude de chute mortelle, zoom de caméra, pouvoirs de
départ, **chronomètre** (illimité, limité, contre-la-montre, défi ; durée, conséquence à
expiration, temps de référence, morts maximum en défi) et **médailles** (seuils de temps
bronze / argent / or / platine, morts maximum pour le platine).

### Mondes (2.184)

Les onglets à droite des onglets de niveaux montrent les **mondes** du niveau. « + Monde » en
ajoute un (1920 px de large, un sol prêt, après un vide) ; un clic sur un onglet cadre ce monde ;
un clic droit (ou la touche Menu) ouvre ses réglages : nom, largeur (± 256 px, refusée si des
objets dépasseraient), « Supprimer ce monde » (avec ses objets ; Ctrl+Z annule). Les autres
mondes sont voilés et ne se sélectionnent pas. Pour passer d'un monde à l'autre, posez un portail
dans chacun : le second se relie tout seul au premier.

### Tuyaux et blocs à frapper (2.186)

« Tuyau » : posez-en deux, le second se relie tout seul au premier (« Tuyau au plafond » : une
sortie par le bas). « Brique », « Bloc à fragments », « Bloc à cœur », « Bloc à liane » : des blocs
d'une case qu'un saut par-dessous ou une frappe sismique par-dessus frappe ; leur contenu et son
nombre (fragments, hauteur de la liane) se règlent dans leurs propriétés.

### Touches des pouvoirs (2.31)

La liste des pouvoirs du niveau qui s'utilisent avec une touche à eux (pouvoirs de départ,
tablettes et stations, pouvoirs donnés par un événement), chacun avec sa touche du clavier
ou de la souris et son bouton de manette : un clic (ou Valider) puis la nouvelle touche, comme
dans les paramètres (toute touche, bouton de souris ou cran de molette ; tout bouton ou
gâchette ; Échap annule). Un pouvoir sans choix garde sa touche *suggérée*. *Proposer* remplit
tout avec les suggestions, sans conflit. Sont signalés : deux pouvoirs sur la même touche (ou
le même bouton), une touche ou un bouton d'une commande de base par défaut. Les touches sont
enregistrées dans le niveau (`powerKeys`, voir LEVEL_FORMAT.md) et ne changent jamais son
empreinte ; chaque joueur peut encore changer les siennes (choix du niveau, pause).

### Événements

Un événement relie un **déclencheur** (entrée/sortie de zone, levier activé, arène
nettoyée, ennemi vaincu, boss commencé / nouvelle phase / vaincu, objet ramassé,
checkpoint, pouvoir utilisé ou débloqué, début du niveau, temps écoulé) à une liste
d'**actions** (ouvrir / fermer / basculer une porte, activer / désactiver un objet, faire
apparaître un ennemi, démarrer le boss, titre, indication, dialogue, travelling caméra,
verrouiller / libérer la caméra, tremblement, flash, musique, son, effet de particules,
temps bonus, donner un pouvoir, soigner, tuer le joueur, terminer le niveau), avec délai
et option « une seule fois ». La source et les cibles se choisissent par pipette dans la
vue.

### Cinématiques

Intro et outro sont des listes d'étapes ordonnées : caméra (déplacement, cadrage sur un
objet, zoom, coupe), attente, titre, dialogue, fondu, flash, tremblement, son, musique,
effet, bandes cinéma, apparition / masquage / marche / animation du joueur, et action
d'événement. Chaque étape a une durée et peut attendre ou non la suivante ; la
cinématique peut être passable. Le bouton *Prévisualiser* lance la cinématique
dans le test.

### Test et sauvegarde

*Tester (F5)* lance le niveau en cours (sans l'enregistrer) depuis le départ ; *Tester ici*
fait apparaître le joueur au centre de la vue. Échap → *Retour à l'éditeur* revient
exactement à l'état précédent. Une sauvegarde automatique est écrite régulièrement dans
`levels/autosave/`, une par niveau (un onglet modifié laissé derrière un autre est aussi écrit,
hors du fil principal) ; *Fichier › Restaurer la sauvegarde automatique* la reprend quand elle
est plus récente que le fichier, par exemple après un arrêt inattendu.

## Éditeur d'ennemis

<p align="center"><img src="media/enemy_editor.png" width="820" alt="Éditeur d'ennemis : Pyrrhax, ses animations et ses statistiques"></p>

Le format des fichiers d'une entité (`enemy.json`, `animation.json`, sa planche), ses règles et le paquet
`.cenemy` des entités créées par un admin : [ENEMY_FORMAT.md](ENEMY_FORMAT.md). Une entité créée en ligne
est en lecture seule ici, comme une native (*Dupliquer pour modifier*).

### La fenêtre

L'éditeur d'ennemis partage la coque de l'éditeur de niveaux (`editors/shared/EditorShell.h`) : même barre
de menus, mêmes onglets, même explorateur, même barre d'état, mêmes poignées entre les panneaux.

* **Barre de menus** (souris, F10 ou Alt puis flèches, manette) — chaque commande appelle la vraie fonction de
  l'éditeur et affiche son vrai raccourci :
  * *Fichier* : Nouvelle entité (Ctrl+N), Ouvrir… (Ctrl+O : le filtre de l'explorateur), Enregistrer (Ctrl+S),
    Tout enregistrer (Ctrl+Maj+S), Dupliquer / Dupliquer pour modifier (Ctrl+D), Exporter… (le paquet `.cenemy`
    et le dossier de ses trois fichiers, dans le dossier des exports, écrits en arrière-plan), Afficher dans le
    dossier, Supprimer…, Fermer l'onglet (Ctrl+W), Éditeur de niveaux, Quitter (Échap) ;
  * *Édition* : Annuler (Ctrl+Z), Rétablir (Ctrl+Y) — l'historique de l'entité affichée ;
  * *Affichage* : Explorateur, Fiche de l'entité, Propriétés, Arène de test, Afficher hitbox et portées,
    Palette de commandes… (Ctrl+Maj+P), Réinitialiser la disposition ;
  * *Entité* : les onglets des propriétés (Général … Boss, *Boss › Parties* pour un boss qui en a, *&lt;dev&gt;*) ;
  * *Tester* : Jouer dans l'arène, Réinitialiser l'arène, Joueur invulnérable, *Tester : <attaque>* pour chaque
    attaque, lecture et relecture de l'animation ;
  * *Aide* : Raccourcis clavier…, Guide des pouvoirs, Palette de commandes….

  À droite de la barre : Annuler / Rétablir, *Enregistrer* (« Enregistrer* » quand l'entité a des modifications)
  et *Quitter*.
* **Onglets** : jusqu'à huit entités ouvertes à la fois, chacune avec tout son état (ses modifications, son
  historique, le rythme de ses images, l'onglet de propriétés affiché, l'attaque et la phase choisies, son
  onglet *&lt;dev&gt;*). Seul l'onglet affiché garde ses rythmes d'images dans le cache des animations (l'arène les
  joue) : en changeant d'onglet, ils sont mis de côté puis rendus, si bien que deux entités qui partagent une
  planche (une native et votre copie) ne se mélangent jamais. Ctrl+Tab / Ctrl+Maj+Tab passent d'un onglet à
  l'autre, Ctrl+W, la croix ou le clic du milieu ferment. Une entité ouverte depuis l'explorateur remplace
  l'onglet affiché s'il n'a aucune modification, sinon elle s'ouvre à côté. Fermer un onglet modifié demande
  *Enregistrer*, *Ne pas enregistrer* ou *Annuler* ; quitter l'éditeur avec des modifications propose *Tout
  enregistrer*, *Ne pas enregistrer* ou *Annuler*.
* **Explorateur** (à gauche, largeur réglable) : un filtre (accents et majuscules ignorés, aussi par
  identifiant), puis
  * *Mes entités* — vos entités, rangées dans **vos dossiers** (virtuels : `editor/explorer.json`, aucun fichier
    ne bouge sur le disque) : *Nouveau dossier*, renommer (F2), supprimer (un dossier non vide demande d'abord,
    ses entités remontent au dossier parent), glisser-déposer à la souris ou *Déplacer vers…* au clavier et à
    la manette ;
  * *Créées en ligne* (s'il y en a) et *Natives* — en lecture seule, rangées par famille puis *Boss* ;
  * *Récents* — les dernières entités ouvertes.

  Chaque ligne montre la première image de l'animation de l'entité (son clip *idle*, sinon la première ligne de
  sa planche ; chargée seulement pour les lignes visibles), son nom et une seconde ligne (famille, *Boss*, PV) ;
  un point marque les entités ouvertes dans un onglet. Double clic, Entrée ou A ouvre ; le clic du milieu ouvre
  dans un nouvel onglet ; clic droit, touche Menu, Maj+F10 ou Y ouvre le **menu contextuel** : Ouvrir, Ouvrir
  dans un nouvel onglet, Renommer (le nom affiché, écrit aussitôt), Dupliquer (*Dupliquer pour modifier* pour
  une native ou une entité créée en ligne : la copie se range dans le dossier de l'original), Exporter…,
  Déplacer vers…, Retirer des récents, Afficher dans le dossier, Supprimer… (vos entités seulement, avec
  confirmation : son fichier est supprimé, les niveaux qui la placent ne la font plus apparaître), Nouvelle
  entité ici, Nouveau dossier. Suppr supprime aussi l'entité choisie (avec la même confirmation).
* **Fiche de l'entité** (sous l'explorateur, poignée pour sa hauteur) : l'entité choisie dans l'explorateur, en
  plus grand, avec son nom, son identifiant, sa famille, ses points de vie, son nombre d'attaques (et de phases
  pour un boss), ce qu'on peut en faire et si elle est ouverte ou modifiée — les valeurs de l'onglet ouvert,
  modifications comprises.
* **Barre d'état** : nom, identifiant, famille, *Votre entité* / *Native · lecture seule* / *Créée en ligne ·
  lecture seule* ; à droite, l'état de l'arène et « Modifications non enregistrées » ou « Enregistré à HH:MM ».
* Les tailles des panneaux (explorateur, fiche, propriétés, aperçu au-dessus de l'arène) et ceux qui sont
  affichés sont gardés (`editor/layout.json`) ; *Affichage › Réinitialiser la disposition* revient à
  l'origine. Sans entité ouverte (tous les onglets fermés), le centre propose *Nouvelle entité* et *Ouvrir…*.
* **ADMINISTRATION › Ennemis** ouvre l'éditeur sur une seule entité, sans onglets ni explorateur : le panneau
  de publication à gauche, *Publier…* (Ctrl+S) dans la barre et dans *Fichier*, *Retour* (Échap).

### L'entité

* **Aperçu animé** : choix de l'animation, lecture / pause, rejouer ; option
  « Afficher hitbox et portées » (détection, attaque, abandon de poursuite).
* **Propriétés** en onglets :
  * *Général* – nom, identifiant, description, famille (créature terrestre, robot,
    volante, tourelle, rapide, lourde, utilisateur de pouvoirs, mini-boss), feuille
    d'animation, taille, échelle du sprite, **teinte du sprite** (couleur qui multiplie
    celles du sprite, vide = ses propres couleurs ; enregistrée dans `tint`), PV, dégâts de
    contact, vitesse, multiplicateur de poursuite. Une variante d'un autre ennemi (les
    échos des boss du Noyau stellaire) porte `variantOf` : l'identifiant de l'original ;
    les notifications du menu n'annoncent que l'original.
  * *IA* – déplacement (immobile, patrouille, surveillance, vol, sauts, fixe) et réaction
    au joueur (aucune, poursuite, garde ses distances, fuite, protège sa zone), portées de
    détection / d'attaque / d'abandon, ligne de vue, seuil de fuite, distance de tir,
    force des sauts.
  * *Attaques* – liste d'attaques (contact, corps à corps, bond, projectile visé, salve en
    éventail, tir en cloche, onde de choc, charge, rayon laser, appel de renforts, pluie de
    projectiles venue d'en haut, éruption au sol) avec télégraphe, durée, recharge, dégâts,
    portée, projectile, rayon d'explosion (bombes), ralentissement infligé (glace, toiles),
    point d'origine (bouche, arme), couleur du rayon et **texture du rayon** (trait
    lumineux, flamme, givre, plasma, sève et ronces, lumière d'étoile ; `beamTexture`) avec
    son **épaisseur** (`beamWidth`) et un aperçu animé — l'aspect seul, hors des empreintes
    des niveaux. La pluie et l'éruption marquent au
    sol, pendant le télégraphe, les endroits où elles vont frapper. Attaques avancées :
    *saut sur le joueur* (trajectoire balistique qui franchit les rebords, onde de choc à
    l'atterrissage), *anticipation* (0 = vise le joueur, 1 = vise l'endroit où il sera, point
    d'atterrissage compris s'il saute), *salves* (plusieurs volées re-visées pendant
    l'attaque), *tête chercheuse* (vitesse de virage et durée du guidage), *impacts
    successifs en ligne* (éruptions ou pluie qui partent du boss et traversent la position
    du joueur, une à une).
  * *Pouvoirs* – téléportation (portée, recharge) et défense frontale (garde).
  * *Résist.* – multiplicateur de dégâts par source (0 = immunisé, < 1 = résistance,
    > 1 = faiblesse).
  * *Butin* – points rapportés et objets lâchés (orbes de vie / d’énergie, éclats) avec
    leur probabilité ; division à la mort (un Gloop se sépare en deux petits).
  * *Boss* – mode mini-boss (jauge de vie, titre affiché), *rage* (après N secondes de
    combat : plus rapide, recharges plus courtes, annonces raccourcies) et phases : nom,
    seuil de PV, multiplicateurs de vitesse, de recharge et de durée d'annonce, nombre
    d'attaques enchaînées (combo), texte d'entrée, renforts, attaques disponibles.
    Un boss ne suit pas de cycle fixe : il choisit selon la situation (distance, joueur en
    l'air ou perché au-dessus de lui, attaques déjà utilisées — jamais deux fois de suite la
    même), recule pour trouver un angle si le joueur est sur une corniche, et punit un joueur
    resté hors de portée (saut, pluie, éruptions, tirs en cloche). Tout passe par le hasard
    déterministe du moteur : un replay rejoue exactement le même combat.
  * *&lt;dev&gt;* – les fichiers de l'entité tels qu'ils sont, à côté du formulaire :
    * `enemy.json` et `animation.json` en texte (police à chasse fixe, numéros de ligne,
      défilement, sélection, Ctrl+C / V / X / A, Ctrl+Z), **vérifiés en direct** avec les vraies
      règles du format ([ENEMY_FORMAT.md](ENEMY_FORMAT.md) : `checkEnemyDefinition`,
      `checkEnemyAnimation`, `checkEnemySprite`) : chaque erreur avec sa ligne, un clic (ou A /
      Entrée dessus) y mène. *Appliquer* donne le texte à l'éditeur (les onglets du formulaire le
      montrent aussitôt) ; il reste grisé tant que le texte a une erreur que l'entité n'avait pas
      déjà (une erreur ancienne est marquée « déjà présent » et ne bloque pas). *Annuler les
      modifications* revient au texte de l'éditeur. Le formulaire modifié, le texte suit tant
      qu'il n'a pas de modification à lui ;
    * `sprite.png`, la planche entière : zoom (pixels nets, molette, *−* / *+* / *Tout voir*),
      déplacement (glisser), la grille des images (frameWidth × frameHeight) et le clip de chaque
      ligne. *Remplacer le PNG…* (sélecteur de fichiers, ou un `.png` déposé sur la fenêtre),
      vérifié d'abord (RGBA 8 bits, exactement la taille que l'animation demande) ; *Exporter le
      PNG* (dossier des exports) ; petites retouches avec les outils du Studio (*Crayon*, *Gomme*,
      *Pipette*, la couleur, *Annuler*).

    Rien n'est écrit par l'onglet : *Enregistrer* écrit l'entité, son animation et sa planche
    (une entité du joueur : sa planche sous son propre nom, `sprites/enemies/user/<id>_<sha12>.png`,
    son animation la nomme) ; dans ADMINISTRATION › Ennemis, *Publier…* publie la définition (une
    nouvelle révision). Une native, et une entité créée en ligne hors administration, restent en
    lecture seule ; leur planche et leurs clips ne changent pas ici (une entité créée en ligne :
    un import avec *Remplacer* les remplace).
* **Arène de test** : l'ennemi évolue avec sa vraie IA ; *Jouer dans l'arène* (ou un clic dans
  l'arène) donne le contrôle du joueur (Échap pour le rendre), *Réinitialiser*, *Tester : <attaque>* force
  l'attaque sélectionnée. Ses boutons tiennent sur une ligne, ou deux quand le milieu est étroit ; une poignée
  règle la hauteur de l'aperçu au-dessus d'elle. Masquée (*Affichage › Arène de test*), elle ne tourne plus.
* Enregistrer : Ctrl+S ; Tout enregistrer : Ctrl+Maj+S ; Annuler / Rétablir : Ctrl+Z / Ctrl+Y ;
  *Aide › Raccourcis clavier…* les rappelle tous.

Les ennemis créés apparaissent immédiatement dans la bibliothèque de l'éditeur de niveaux.

## Éditeur du HUD

*Paramètres › Jeu › « Personnaliser le HUD »* (ou `CosmicPlatformer --hud-editor`). Depuis le
menu pause (onglet *Réglages*), la flèche « › » de la ligne « Mode concentré » (ou → sur cette ligne) l'ouvre
directement sur l'onglet « Mode concentré » (`makeHudEditor(…, tab)`).

L'écran montre, réduit, le vrai HUD du jeu dessiné sur un vrai niveau (quatre pouvoirs portés
et un combat de boss en cours, pour que tout soit visible). À droite, la liste des éléments :
vie et énergie, pouvoirs, éclats et reliques, chronomètre, barre de progression, vie du boss.

* **Déplacer** : glisser l'élément dans l'aperçu, ou ses curseurs « Position horizontale » et
  « Position verticale » (clavier, manette). 0 % colle l'élément au bord gauche (ou haut),
  100 % au bord droit (ou bas).
* **Taille** : molette sur l'aperçu, ou le curseur « Taille » (50 à 200 %) ; l'élément grandit
  autour de son centre.
* **Afficher** : masque ou montre l'élément (le chronomètre et la barre de progression
  reprennent les réglages « Afficher le chronomètre » et « Barre de progression »).
* **Place et taille par défaut**, **Tout réinitialiser** : reviennent à la disposition d'origine.

Deux éléments ne se chevauchent jamais et restent dans l'écran : un changement qui le ferait
est refusé (en glissant, l'élément suit l'obstacle sur l'autre axe) et le message sous
l'aperçu dit ce qui gêne. Une disposition qui se chevauche déjà (fichier modifié à la main,
écran d'un autre format) est montrée en rouge et ne peut pas être enregistrée tant que le
conflit n'est pas réglé. La disposition est enregistrée dans `saves/settings.json`
(`gameplay.hud` : pour chaque élément `scale`, `visible`, et `x`, `y` en fraction de l'écran
quand il a été déplacé ; `progressBar` vaut 3 quand la barre a été placée dans l'éditeur).

---

[← Retour à l'accueil (README)](../README.md)
