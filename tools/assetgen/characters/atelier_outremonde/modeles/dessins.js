export const meta = {
  name: 'bestiaire-lacs-dessins',
  description: "Outremonde, région « Les Lacs du dessous » : dessine les créatures données (planches animées ×1 et ×4), chaque planche relue par un critique puis retouchée",
  phases: [
    { title: 'Dessiner', detail: 'un agent par planche écrit son script et rend sa planche' },
    { title: 'Critiquer', detail: 'un critique par planche cherche les défauts à l’œil' },
    { title: 'Retoucher', detail: 'le dessinateur corrige ce que le critique a trouvé' },
  ],
}

const S = '<atelier>'
const WT = `${S}/wt_lacs`
const B = `${S}/bestiaire/lacs`
const TIRS = 'outremonde_projectiles_lacs'
const CREATURES = ['perlaguet', 'souffleau', 'tufarque', 'tirecoque', 'affleurine', 'bercelame', 'larmiere', 'buvonde']
const BOSS = 'leviathan_pale'

const wanted = Array.isArray(args) ? args : []
const items = wanted.map(id => ({ id, kind: id === BOSS ? 'boss' : id === TIRS ? 'tirs' : CREATURES.includes(id) ? 'creature' : null }))
const unknown = items.filter(it => !it.kind).map(it => it.id)
if (!items.length || unknown.length) return { erreur: `args attendu : une liste d'identifiants parmi ${[...CREATURES, BOSS, TIRS].join(', ')} ; inconnus : ${unknown.join(', ') || '(liste vide)'}` }

const SHEET = {
  type: 'object',
  properties: {
    id: { type: 'string' },
    script: { type: 'string', description: 'chemin du script écrit' },
    frame: { type: 'array', items: { type: 'number' }, description: '[largeur, hauteur] du cadre' },
    box: { type: 'array', items: { type: 'number' }, description: '[x0, y0, x1, y1] boîte de collision dans le cadre' },
    pivot: { type: 'array', items: { type: 'number' } },
    clips: {
      type: 'array',
      items: {
        type: 'object',
        properties: {
          name: { type: 'string' },
          frames: { type: 'number' },
          timing: { type: 'string', description: 'fps ou durées' },
          loop: { type: 'boolean' },
          events: { type: 'string' },
        },
        required: ['name', 'frames'],
      },
    },
    points: { type: 'string', description: 'points utiles en pixels du cadre : origine des tirs, cœur, etc.' },
    contact: { type: 'string', description: 'chemin de la planche-contact finale' },
    x4: { type: 'string', description: 'chemin du rendu ×4' },
    ecarts: { type: 'string', description: 'écarts à la fiche et pourquoi ; défauts restants' },
    kit: { type: 'string', description: 'manques ou défauts du module commun rencontrés' },
  },
  required: ['id', 'script', 'frame', 'clips', 'contact'],
}

const VERDICT = {
  type: 'object',
  properties: {
    note: { type: 'number', description: 'note sur 10 (8 = bon à livrer)' },
    bon: { type: 'boolean', description: 'vrai si la planche peut partir telle quelle' },
    defauts: {
      type: 'array',
      items: {
        type: 'object',
        properties: {
          clip: { type: 'string' },
          image: { type: 'string' },
          probleme: { type: 'string' },
          correction: { type: 'string' },
          gravite: { type: 'string', enum: ['bloquant', 'important', 'mineur'] },
        },
        required: ['probleme', 'correction', 'gravite'],
      },
    },
    points_forts: { type: 'string' },
  },
  required: ['note', 'bon', 'defauts'],
}

const COMMUN = `
Tu dessines pour COSMIC PLATFORMER, un jeu de plateformes en pixel art dont TOUTES les images sont produites par des scripts Python (numpy + Pillow), jamais à la main. Le joueur attend un bestiaire inédit et BEAU pour « l'Outremonde », un monde caché. Quatre régions sont dessinées (« Les Racines suspendues » : bois, feuilles et sève ; « Les Conduits » : cuivre, fer bleui, vapeur ; « Les Sables creux » : grès en strates, sel, verre de fulgurite ; « La Forge noyée » : pièces de fonte noire trouées, éclairées d'en bas) ; tu dessines la CINQUIÈME : « Les Lacs du dessous » — des bêtes AVEUGLES et DÉCOLORÉES d'une eau sans lumière, faites d'une chair laiteuse gris-mauve que la lumière traverse et du calcaire (le tuf) que l'eau a déposé dessus, goutte à goutte. Elles n'ont pas été dessinées pour nager : elles portent leur coquille de tuf, attendent sous l'eau noire, retiennent leur souffle, dérivent. Rien n'est bleu vif, rien n'est en cristal : ni « ennemis de glace », ni aquarium, ni poisson. Quatre signes sur chaque bête : DEUX MATIÈRES qui se touchent sans se mélanger (une chair molle gris-mauve et un calcaire beige à bords rongés, la chair toujours du côté du cœur — l'Affleurine, la Bercelame et le Souffleau n'ont que la chair, la Buvonde que du tuf) ; AUCUN ŒIL, jamais : à la place trois pores d'1 px en ligne brisée (quatre pour le gardien), jamais deux voisins à la même hauteur ; la lumière vient D'EN HAUT, cassée par la surface de l'eau (une bande claire et un reflet d'1 px en deux ou trois morceaux inégaux sur le dessus de chaque pièce haute) ; la VEINE, un trait d'1 px rouge sombre qui relie le cœur à la crête, visible à travers la peau. La CRÊTE : des BRANCHIES rouge sombre, deux plumes (huit courtes pour le gardien), toujours ensemble et d'UN seul côté, de longueurs différentes, couchées au repos, dressées pendant toute annonce, jamais au même endroit d'une bête à l'autre. Le CŒUR CORAIL en HARICOT (une grande poche et, en bas d'un côté, une petite qui en dépasse ; son liseré sombre ne se voit que dessous et derrière — un disque clair cerclé de sombre serait un œil) : toujours le point le plus clair de l'image. Le joueur a dit : « toutes les nouveautés doivent avoir des textures/sprites animés, sinon ça ne va pas être joli », et il a montré des phénix en pixel art comme niveau d'ambition (couches superposées, crête, cœur lumineux, variantes) — on s'en inspire, on ne copie rien, et rien ne vient d'un personnage d'un jeu existant.

OÙ TRAVAILLER : uniquement dans la copie de travail ${WT} (lance tout depuis sa racine : cd ${WT}). Ne touche JAMAIS à /home/user/PlatformGame (une compilation et des tests y tournent : n'y lis et n'y écris rien, n'y lance rien). Ne compile rien, ne committe rien (aucune commande git qui écrit), n'arrête aucun programme que tu n'as pas lancé. Tes fichiers temporaires vont dans ${B}/essais/<id>_tmp (lance tes commandes avec TMPDIR=${B}/essais/<id>_tmp, après l'avoir créé) : n'écris rien directement sous /tmp et n'y supprime rien, d'autres équipes y travaillent. La machine est partagée avec ces tests : pas de rendu en boucle ni de calcul lourd inutile, un rendu à la fois, et le ×4 une seule fois à la fin. D'autres dessinateurs travaillent en même temps dans le même dossier, chacun sur SON fichier : tu ne crées et ne modifies que le(s) fichier(s) que ta tâche nomme ; tu ne modifies ni le module commun (tools/assetgen/characters/outremonde_common.py : il est FINI, son interface ne change plus) ni aucune image existante (les planches des quatre autres régions sont livrées) ; tu ne lances jamais outremonde_sheets.py (il importerait les scripts à moitié écrits des autres).

À LIRE D'ABORD, EN ENTIER :
1. ${B}/fiches/_style.md — la direction artistique de la région (les quatre signes, les matières et leurs cinq tons, le plafond de clarté, les fonds, le cœur corail en haricot et ses états, le corail réservé, la crête de branchies, le signal universel, la mort type « l'eau s'en va », le « hurt » commun, la notation des dessins, les marges, les valeurs communes).
2. Ta fiche (son chemin est donné plus bas) : elle fixe le cadre, la boîte de collision, le pivot, le dessin partie par partie, et les clips (nom, ordre, nombre d'images, cadence ou durées, boucle, ce qui bouge). Les NOMS des clips, leur ORDRE, leur NOMBRE D'IMAGES et leurs DURÉES sont contractuels (les définitions du jeu les citent) ; le cadre, la boîte et le pivot aussi. Les P, T, E et px de la fiche se recopient tels quels dans les pièces du module commun (sa palette PAL["lacs"] fait foi pour les couleurs), à un pixel près là où c'est possible.
3. La docstring de tools/assetgen/characters/outremonde_common.py (le mode d'emploi complet du kit : palettes par région, le tableau « Pieces of the Lacs du dessous » — oval, turned, swung, sag, glints, thread (LA VEINE, les plis, les côtes), flesh (la chair), tuf (le calcaire), growth, pores (À LA PLACE DES YEUX), gills (LA CRÊTE), pouches (LE CŒUR), almond (le cœur du gardien), pearl, strand, airhole, basin, gours, tear, bubble, tidemark, drain, weep, pale, ebb, ebb_death… et les recettes « Without a piece of their own » qui nomment ta créature —, l'animation, la planche, les options --assets / --scale / --out / --contact, et les deux exemples complets à copier : « Caillot » (une créature des Lacs) et le gardien des Lacs) et le code des pièces que tu utilises. La docstring fait foi si elle contredit ce message. La planche de démonstration du kit, à regarder avant de commencer : ${B}/essais/kit_demo.png (et kit_demo_x4.png) ; son script ${B}/essais/kit_demo.py montre chaque pièce en service sur les neuf bêtes au repos.
Conseils de l'auteur du kit (premier rapport) :
- Relisez votre fiche avant de commencer : elles ont été réécrites à 08:03 UTC.
- Recopiez les P, T et E des fiches tels quels. Ne recopiez ni les polygones éclairés ou d'ombre ni les reflets : flesh et tuf les font. Utilisez light= ou dark= seulement pour une ombre voulue, comme le creux du front du gardien.
- Cœur : at = coin haut gauche du E « grande poche », r = sa largeur (Perlaguet 5 ; Souffleau et Buvonde 6 ; Tirecoque, Affleurine, Bercelame, Larmière 7 ; Tufarque 8). Ne dessinez pas le liseré vous-mêmes. La veine se trace avant le cœur.
- Le Perlaguet n'a ni veine ni pores. La Larmière n'a pas de veine : deux thread en P.tuf, tone=1, autour du col.
- Ordre : pièces arrière (shade=1), crête qui pend, flesh, airhole, crête posée, tuf, veine, pouches, pores, puis ce qui tombe.
- Un seul y arrondi pour toute la bête à chaque image, sinon les pores se retrouvent à la même hauteur et la pièce refuse.
- Crête : les deux plumes du même côté, de longueurs différentes, jamais pendues dans le vide.
- Coins nets (haillons, éventail, lames, draperie coupée) : soft=0 à 0.7. Lames : bite=0. Au-dessus de 12 px de bord droit, laissez bite=1.
- Draperies du gardien : trois, inégales, bouts ronds ou coupés, reliées par la bande de tuf. Pointues ou régulières, elles font une mâchoire.
- Perles : jamais deux côte à côte à la même hauteur sur la peau, cela fait deux yeux.
- Éclats : burst(..., tone=1) ; le blanc est réservé au cœur qui frappe et au reflet des tirs.
- Mort : redessinez le tuf à chaque image avec turned (voir rubble dans l'exemple) plutôt que shell=, qui rend le ×1 et le ×4 moins semblables (75 à 80 %).
- Une bête qui vole : ebb(..., drop= distance au sol).
- Le moteur teinte toute la bête en rose à l'annonce : faites bouger une grande forme, pas un détail.
Conseils de l'auteur du kit (version finale, après sa retouche) :
- Recopier l'exemple du Caillot (créature) ou celui du gardien, puis changer le dessin.
- Marges : 1 px vide à gauche, à droite et en haut, contour compris, dans TOUTES les poses. La crête dressée et le recul de la blessure (dx=-1) sont les fautifs habituels : élargir l'image plutôt que rogner la pose.
- Un seul battement : y = round(...) de la respiration, ajouté tel quel à toutes les pièces, pores compris, sinon pores arrête la construction.
- Mort avec du calcaire : ebb de la chair seule, et le tuf posé par-dessus avec shatter ou turned, pièce par pièce comme le dit la fiche. Mesuré sur un petit chapeau : 90 à 98 % de ressemblance ×1/×4, contre 70 à 86 % avec shell=. shell= ne sert qu'à un essai.
- Perles : jamais deux côte à côte à la même hauteur dans un cerne, cela fait des yeux.
- Anneaux de la Larmière : trait P.tuf ton 1, puis le même 1 px plus bas en P.flesh ton 3 ; sans cette ombre ils ne se voient pas.
- gours : fill=0 au repos, l'eau seulement à l'annonce. basin penchée : level de 1 à 2, avec un trickle au bord bas.
- tuf avec bite=0 pour les lames du Tirecoque. Reflets nets à partir de 7 px.
- Gardien : tout régler en ×1, lancer le ×4 en dernier et en arrière-plan, compter 1,5 à 3 s par image (jusqu'à 7,5 s mesurées une fois, machine partagée).
- Gardien peint d'après sa fiche, à réutiliser : <atelier>/bestiaire/lacs/essais/gardien_kit.py
4. ${S}/bestiaire/notice_sprites.md, sections 1 et 3 (conventions des planches, pièges du ×4).
Écris REGION = "lacs" dans ta classe (palette et fonds de planche-contact de la région : #0c1424 et #13263a).

MÉTHODE (obligatoire) : dessine, rends, REGARDE, corrige. À chaque passe, écris une planche-contact d'essai (${B}/essais/<id>_v1.png, _v2.png…, avec --assets ${B}/essais/<id>_assets pour ne rien poser dans assets/ tant que ce n'est pas bon) et ouvre-la avec l'outil de lecture d'image. Fais au moins trois passes. Juge comme un directeur artistique exigeant :
- la silhouette se reconnaît en ombre et correspond à celle de la fiche ; elle se lit en une demi-seconde sur les deux fonds bleu-noir de la région : le gris-mauve chaud et le beige s'en détachent par la TEINTE autant que par la clarté, chaque pièce haute garde sa bande claire et son reflet cassé d'1 px sur le dessus ;
- les signes de la famille sont là : deux matières qui se distinguent (chair molle, calcaire rongé sans arête droite de plus de 12 px, sauf les lames du Tirecoque) ; aucun œil, nulle part (ni disque clair cerclé de sombre, ni deux perles ou deux pores côte à côte à la même hauteur) ; la lumière d'en haut ; la veine ; la crête de branchies visible au repos et nettement DRESSÉE pendant l'annonce, ses plumes ensemble d'un seul côté et de longueurs différentes (deux plumes symétriques feraient des cornes ; couchées, elles ne pendent jamais dans le vide à l'arrière : cela fait une trompe ou un bec) ; le cœur corail en haricot porte les pixels les plus clairs de l'image ; aucune surface au-dessus du plafond de clarté ; rien de bleu vif, rien de cristallin ; l'eau seulement en traits, en gouttes et en bulles, jamais en volume ; aucun autre rouge ni rose que le cœur, la crête et la veine ;
- l'animation vit : aucun clip figé, de l'anticipation avant le coup, de la MOLLESSE et du POIDS (la chair s'affaisse, respire, traîne ; le calcaire est rigide et tourne autour de sa charnière) ; le signal universel (pendant toute annonce d'attaque le cœur gonfle, puis devient tout entier #ffe6df, puis tout entier #ffffff avec son liseré complet #2a2430, la crête passe à mi-hauteur puis se dresse ; pose complète à l'avant-dernière image au plus tard ; le moteur ajoute une lueur rouge-rose sur toute la bête pendant l'annonce : ce qui doit se lire est la SILHOUETTE, fais bouger une grande forme et pas un détail) ; la mort type « l'eau s'en va » (image 0 blanchie ; image 1 le cœur se fêle d'une croix et l'eau coule ; image 2 le cœur s'éteint, la veine et la crête deviennent grises, les tons clairs tombent d'un cran ; ensuite la bête SE VIDE : la chair s'aplatit comme un drap mouillé, le calcaire qu'elle portait reste debout un instant puis se couche en morceaux ENTIERS ; il reste au sol un cerne de calcaire d'1 px et une à cinq perles ; jamais d'explosion, jamais d'éclats de glace, jamais une image vide) ; le « hurt » commun de la direction artistique ;
- les marges de la direction artistique sont tenues : au moins 1 px vide autour du dessin, contour compris, dans toutes les poses, sauf en bas où la bête touche le sol ; dans aucune image d'aucun clip une partie pleine ne touche le bord gauche, droit ou haut du cadre (crête dressée, recul de la blessure, gerbes et gouttes compris : lis la sortie de la construction, le kit AVERTIT d'un bord touché mais ne refuse pas) ; aucun pixel perdu, aucun trou dans le contour, aucun pixel noir pur dans une image de mort ; la créature regarde à DROITE ; les pieds d'une créature au sol touchent la dernière rangée de pixels du cadre dans idle ;
- les volumes sont modelés (bande claire du dessus, ombre, lumière qui ressort dessous, tons francs), pas des aplats ni des taches ; les petites pièces (pores, cœur, plumes, perles) gardent la même forme et la même place d'une image à l'autre quand elles ne sont pas censées bouger.
Quand c'est bon : rends la planche ×1 dans assets/ (commande sans --assets), le ×4 avec --scale 4 --out ${B}/x4 (le kit vérifie qu'il s'agit du même dessin ; regarde aussi une image du ×4 pour vérifier qu'il est plus fin et pas un simple agrandissement ; si le kit avertit d'une ressemblance trop faible sur une image de mort, pose le tuf pièce par pièce avec turned ou shatter au lieu de shell=), et écris la planche-contact FINALE dans ${B}/review/<id>.png (seulement la version que tu juges livrable : ce fichier est montré au joueur dès qu'il apparaît).
`

function tache(it) {
  if (it.kind === 'creature') return `${COMMUN}
TA CRÉATURE : « ${it.id} ». Ta fiche : ${B}/fiches/${it.id}.md. Tu écris UN fichier : tools/assetgen/characters/outremonde_${it.id}.py (sur le modèle de l'exemple « Caillot » de la docstring du kit ; les scripts des quatre autres régions, par exemple tools/assetgen/characters/outremonde_souchard.py, outremonde_rivetin.py, outremonde_portejarre.py et outremonde_tenaillon.py, montrent un script complet), qui produit assets/sprites/enemies/${it.id}.png et assets/animations/${it.id}.json.
RETOUR : la structure demandée (cadre, boîte, pivot, la liste exacte des clips tels que la planche les contient, les points utiles — origine des tirs, centre du cœur — en pixels du cadre, les chemins, tes écarts à la fiche et les manques du kit).`
  if (it.kind === 'boss') return `${COMMUN}
TA CRÉATURE : le gardien de la région, « Le Léviathan pâle » (id ${BOSS}) : une VAGUE qui a oublié de retomber, et sur laquelle la grotte a eu le temps de couler. Trois nappes de chair sans couleur, l'une derrière l'autre, chacune plus haute que la précédente ; la dernière s'avance en une corniche plate et mince, cassée net, et sous elle pendent trois draperies de chair très inégales, reliées en rideau par une bande de calcite ; le tout posé sur un pied de gours (les petites marches que l'eau bâtit). À travers la peau, cinq côtes de calcaire suivent le fil de l'eau. Le cœur bat BAS, au front de la vague, en amande debout, derrière trois côtes de chair. La crête : huit branchies courtes plaquées le long de tout le dos. Ni tête, ni œil, ni bouche, ni nageoire, ni queue, ni tentacule, ni anneaux : il EST la forme de l'eau. LE PIÈGE (relevé par le critique du kit) : peint sans soin, il se lit comme une tête de cétacé ou de serpent, gueule ouverte et trois crocs pâles. Il ne doit JAMAIS faire une tête : les draperies sont trois, INÉGALES, à bouts ronds ou coupés, molles, reliées par la bande de tuf (pointues ou régulières, elles font une mâchoire) ; la corniche est plate et mince, pas un museau ; quand la lèvre descend, regarde son OMBRE et corrige jusqu'à ce qu'on voie une vague qui déferle. Grand cadre de 160×128, pivot [76, 128], 17 rangées de 8 images (×1 : 1280×2176 px ; ×4 : 5120×8704 px) — la pièce maîtresse du bestiaire de la région, celle que le joueur regardera le plus longtemps. JAMAIS un giga-boss : un gardien de région. Ta fiche : ${B}/fiches/${BOSS}.md (longue : lis-la en entier, y compris le plan des parties de frappe, la liste des clips et ceux que plusieurs attaques partagent, l'endroit où se frappe le cœur et la salle). Tu écris tools/assetgen/characters/outremonde_${BOSS}.py, qui produit assets/sprites/enemies/${BOSS}.png et assets/animations/${BOSS}.json. Pars de l'exemple du gardien des Lacs de la docstring du kit et du gardien déjà peint d'après la fiche par l'auteur du kit : ${B}/essais/gardien_kit.py (repos, coup, mort — à réutiliser et à compléter, pas à recopier sans regarder). Regarde comment sont faits les quatre gardiens livrés, étiquetés pour les parties de frappe : tools/assetgen/characters/outremonde_aieule_racine.py, outremonde_ver_conduits.py, outremonde_reine_sables.py et outremonde_fondeur.py (leurs planches sont assets/sprites/enemies/aieule_racine.png, ver_conduits.png, reine_sables.png et fondeur.png), et un boss plus ancien pour l'ampleur attendue : tools/assetgen/characters/boss_c_mycelia.py. Pièces du gardien dans le kit : flesh pour les nappes (une fonction de points à toi déforme ENSEMBLE la lèvre, le creux, la bande de calcite, les draperies, la veine et les branchies quand la lèvre descend de 34 px, se redresse ou s'enroule : voir l'exemple de la docstring), swung pour les draperies, tuf pour la bande de calcite et les cinq côtes, almond pour le cœur derrière ses trois côtes de chair (jamais sans elles), gills à huit plumes (w=((2, 4),), tones=(2, 1), teeth=0 : elles suivent le bord des nappes, jamais une pointe en l'air, jamais une aigrette ni une crinière), gours pour le pied (fill=0 au repos, l'eau seulement à l'annonce), pores à quatre points au MILIEU du corps. Cale d'abord toutes les images en ×1 avant de lancer le ×4 : il pèse 44,6 millions de pixels, 1,5 à 3 s de calcul par image et bien plus quand la machine est chargée (jusqu'à 7,5 s mesurées) — compte dix minutes au moins, lance-le UNE seule fois, à la fin, en arrière-plan, quand le ×1 est jugé livrable. Mort : celle de l'exemple (la peau se vide avec ebb, les cinq côtes de calcaire apparaissent, restent debout puis se couchent l'une après l'autre, redessinées à chaque image avec turned ; rien ne flotte, aucune image vide, aucun pixel noir pur).
PARTIES DE FRAPPE : la fiche donne les parties (cœur = FAIBLE ×2, l'amande, son liseré, son centre ET les trois côtes de chair devant lui ; pied = ARMURE ×0,5, les gours et leurs marches ; corps, crête, draperies = NORMAL ×1 ; partsFromVersion 17). Lis docs/HITPARTS.md et tools/assetgen/hitparts.py (liste RIGS, options --rig-labels, --only, --check) et regarde comment les entrées de aieule_racine, de ver_conduits, de reine_sables et de fondeur y sont faites : étiquette chaque pièce dessinée (cv.tag = "…") sur CHAQUE image de CHAQUE clip (aucune image sans partie, même à la fin de death), vérifie que le kit commun transmet bien ces étiquettes à travers flash, weep, pale, drain et ebb (contrôle qu'aucune couleur parasite ne sort en mode étiquettes). Tu es le seul à pouvoir modifier tools/assetgen/hitparts.py dans cette copie de travail : ajoute l'entrée de ${BOSS} à RIGS, après 'fondeur', telle que la fiche la donne ('leviathan_pale': ('outremonde_leviathan_pale:leviathan_pale', ['corps', 'cœur', 'crête', 'draperies', 'pied'])). La définition data/enemies/${BOSS}.json n'existe pas encore dans la copie de travail (elle sera posée à l'intégration) ; elle est écrite en notation compacte dans la fiche et dans ${B}/conception_v3.json (clé « boss ») : fabrique-toi une définition provisoire sous ${B}/essais/ (jamais dans data/) — les scripts de ${B}/essais/v3/ (defs.py, construire.py, gard.py : lis-les avant de t'en servir) savent déjà lire cette notation —, et dis dans ton retour les commandes exactes qui resteront à lancer une fois la définition posée, avec le bloc "parts" à y mettre. Ne lance JAMAIS hitparts.py sans --only ${BOSS} (sans cette option il supprime des fichiers).
RETOUR : la structure demandée, avec dans « points » l'origine de chaque attaque (lèvre, cœur, pied, draperies, dos…) en pixels du cadre, comparée aux « origin » de la fiche, et dans « ecarts » tout ce qui reste à faire pour les parties de frappe.`
  return `${COMMUN}
TA TÂCHE : la planche des six TIRS inédits de la région (bulle_fond, larme_blanche, bulle_berceuse, perle_caverne, embrun_pale, lait_de_lune, dans cet ordre). Ta fiche : ${B}/fiches/_projectiles.md. Tu crées une NOUVELLE planche : assets/sprites/projectiles/${TIRS}.png (6 rangées de 4 images : 64×96 en ×1, 256×384 en ×4) et assets/animations/${TIRS}.json, au même format exactement que assets/animations/outremonde_projectiles_forge.json (lis-le, et lis son générateur tools/assetgen/outremonde_projectiles_forge.py : cadres, pivots, cadence, boucle, options) ; le moteur ira y chercher tout clip absent des planches précédentes. On ne modifie jamais une planche existante. Les noms de clips ne doivent exister ni dans assets/animations/projectiles.json, ni dans outremonde_projectiles.json, ni dans outremonde_projectiles_conduits.json, ni dans outremonde_projectiles_sables.json, ni dans outremonde_projectiles_forge.json (vérifie-le par script). Cases 16×16, 4 images par clip, 14 images par seconde, boucle, pivot [8, 8], dessin orienté vers la droite (le moteur tourne les tirs selon leur direction — lis la fiche : la goutte de lait de lune est dessinée tournée vers la DROITE comme les autres).
Tu écris UN fichier : tools/assetgen/${TIRS}.py, copié de tools/assetgen/outremonde_projectiles_forge.py (que tu ne modifies pas ; la docstring du kit dit quoi changer : P = PAL["lacs"], NAME, CLIPS, region, et "outremonde_projectiles_forge" ajouté aux planches qu'il contrôle), avec les mêmes options (--assets DIR, --scale 4 --out DIR qui écrit DIR/sprites/projectiles/${TIRS}.png, --contact FICHIER.png). Les recettes de la docstring : bubble(cv, (8, 8), 5, P.solid(P.water), gleam=P.flare) et son intérieur vu à travers (deux canevas, over(fade(inside, 0.6), ring)) ; tear ou droplet en P.flesh ; pearl(cv, (8, 8), 4, P.nacre, turn=i / 4) ; spray en P.bare(P.tuf) ; burst(cv, c, r, P.flare, tone=1). Chaque tir garde son bord clair ou son reflet blanc, un centre #ffe6df ou #ff9a8c et un contour : il doit se lire en un coup d'œil à sa vraie taille (16 px) sur les deux fonds bleu-noir de la région, se distinguer des cinq autres par sa silhouette, et porter la matière de son tireur (bulle d'air, larme de calcite, bulle de lait, perle de caverne, trait d'écume, pâte blanche des grottes). Planche-contact finale : ${B}/review/${TIRS}.png.
RETOUR : la structure demandée (id = ${TIRS}, frame [16, 16], les six clips, les chemins, tes écarts).`
}

function critique(it, d) {
  return `Tu es directeur artistique d'un jeu de plateformes en pixel art (COSMIC PLATFORMER) et tu relis UNE planche du bestiaire de « l'Outremonde », région « Les Lacs du dessous » (des bêtes aveugles et décolorées d'une eau sans lumière : une chair laiteuse gris-mauve et le calcaire beige à bords rongés que l'eau a déposé dessus, aucun œil mais trois pores, la lumière d'en haut, une veine visible, une crête de branchies rouge sombre d'un seul côté, un cœur corail en haricot), avant qu'elle parte chez le joueur, qui est exigeant (« sinon ça ne va pas être joli ») et qui a donné comme niveau d'ambition des phénix en pixel art à ailes en couches, crête et cœur lumineux. Ton rôle est de trouver ce qui ne va pas : sois sévère et précis, une planche moyenne ne passe pas. Travail en LECTURE SEULE : ne modifie aucun fichier (tu peux écrire des agrandissements d'examen dans ${B}/essais/critique_${it.id}/ ; n'écris rien directement sous /tmp et n'y supprime rien). Ne lis et ne lance rien dans /home/user/PlatformGame (une compilation et des tests y tournent).

Pièces à examiner (ouvre les images avec l'outil de lecture d'image ; agrandis au besoin avec un petit script Pillow, en « plus proche voisin ») :
- la direction artistique : ${B}/fiches/_style.md ; la fiche : ${B}/fiches/${it.kind === 'tirs' ? '_projectiles' : it.id}.md
- la planche-contact finale : ${d.contact}
- la planche ×1 du jeu : ${WT}/assets/sprites/${it.kind === 'tirs' ? 'projectiles' : 'enemies'}/${it.id}.png et son animation ${WT}/assets/animations/${it.id}.json
- le rendu ×4 : ${d.x4 || '(non rendu)'}
- le script : ${d.script}
- des planches de référence pour le niveau attendu : celles des quatre régions livrées, ${WT}/assets/sprites/enemies/souchard.png, lumignon.png, aieule_racine.png, rivetin.png, girovanne.png, ver_conduits.png, portejarre.png, reine_sables.png, tenaillon.png, fondeur.png ; la démonstration du kit de la région ${B}/essais/kit_demo_x4.png
Ce que le dessinateur déclare : ${JSON.stringify({ frame: d.frame, box: d.box, pivot: d.pivot, clips: d.clips, ecarts: d.ecarts })}

Contrôle, image par image :
1. CONTRAT : cadre, boîte, pivot, noms/ordre/nombre d'images/durées/boucles des clips conformes à la fiche (compare le JSON d'animation à la fiche) ; regard à droite ; pieds au sol sur la dernière rangée (créature au sol) ; marges de la direction artistique tenues (1 px vide autour, sauf en bas) ; rien de coupé par le cadre dans aucune image.
2. LECTURE : silhouette conforme et reconnaissable en ombre ; lisible en une demi-seconde sur les deux fonds de la région (#0c1424 et #13263a) ; les signes de la famille sont là (deux matières qui se distinguent, AUCUN ŒIL — ni disque clair cerclé de sombre, ni deux perles ou deux pores à la même hauteur —, la bande claire et le reflet d'en haut, la veine, la crête de branchies visible au repos et d'un seul côté, le cœur corail en haricot porteur des pixels les plus clairs, son liseré seulement dessous et derrière au repos) ; aucune surface au-dessus du plafond de clarté ; rien de bleu vif ni de cristallin ; l'eau seulement en traits, gouttes et bulles ; aucun autre rouge ni rose que le cœur, la crête et la veine. Pour le gardien : est-ce une VAGUE, ou lit-on une tête (cétacé, serpent) à gueule ouverte et à crocs ? Regarde son ombre dans chaque clip.
3. ANIMATION : chaque clip vit (compare les images deux à deux : y a-t-il des images identiques ou quasi identiques ? des sauts incohérents ? une pièce qui se détache ou clignote, un pore, un cœur ou une plume qui change de forme ou de place sans raison ?) ; de la mollesse et du poids ; anticipation et impact des attaques ; le signal universel (cœur qui gonfle, puis tout #ffe6df, puis tout #ffffff avec liseré complet + crête dressée pendant toute annonce, pose complète à l'avant-dernière image, et une GRANDE forme qui bouge : le moteur teinte toute la bête en rose) ; la mort type « l'eau s'en va » (cœur fêlé puis éteint dès l'image 2, veine et crête grises, la chair se vide en drap mouillé, le calcaire reste debout puis se couche en morceaux entiers, il reste un cerne et des perles, ni explosion ni éclats, aucune image vide, AUCUN pixel noir pur #000000 dans le dessin : compte-les par script).
4. FINITION : volumes modelés et non aplats, contour continu, pas de pixels perdus ni d'ergots clairs isolés qui dépassent de la silhouette, pas de bouillie à la taille réelle ; le ×4 est le même dessin plus fin (réduis-le au quart et compare), ni flou ni simplement agrandi.
5. NIVEAU ET FAMILLE : est-ce au niveau des planches livrées des quatre autres régions, digne de l'ambition donnée par le joueur, et de la même main qu'elles (même trait, même soin) tout en se reconnaissant d'un coup d'œil comme une bête des Lacs du dessous — ni plante, ni tuyau de cuivre, ni roche feuilletée, ni pièce de fonte, ni poisson, ni créature de glace ?
Rends ta note sur 10, « bon » (vrai seulement si tu livrerais tel quel) et la liste des défauts, chacun avec le clip, l'image et la correction concrète à faire dans le script.`
}

function retouche(it, d, v) {
  return `${COMMUN}
TA TÂCHE : RETOUCHER une planche déjà dessinée, d'après la relecture d'un directeur artistique. Le script existe : ${d.script} (c'est le seul fichier que tu modifies${it.kind === 'boss' ? ', avec tools/assetgen/hitparts.py si besoin' : ''}). ${it.kind === 'tirs' ? `Fiche : ${B}/fiches/_projectiles.md.` : `Fiche : ${B}/fiches/${it.id}.md.`}
Relecture (note ${v.note}/10) — défauts à corriger, les bloquants et les importants d'abord, les mineurs ensuite s'ils sont justes :
${JSON.stringify(v.defauts, null, 1)}
Points forts à ne pas perdre : ${v.points_forts || '(non précisés)'}
Vérifie chaque défaut sur l'image avant de corriger (le critique peut se tromper : dis-le alors dans « ecarts »), corrige dans le script, rends, REGARDE la nouvelle planche-contact, recommence jusqu'à ce que ce soit réglé sans rien casser du contrat (cadre, boîte, pivot, clips). Puis rends de nouveau le ×1 dans assets/, le ×4 dans ${B}/x4, et remplace la planche-contact finale ${d.contact}.
RETOUR : la même structure qu'au premier rendu, à jour.`
}

const results = await pipeline(
  items,
  it => agent(tache(it), { label: `dessiner:${it.id}`, phase: 'Dessiner', schema: SHEET, effort: 'high' }),
  (d, it) => d
    ? agent(critique(it, d), { label: `critiquer:${it.id}`, phase: 'Critiquer', schema: VERDICT })
        .then(v => ({ d, v }), e => ({ d, v: null, erreur: e.message }))
    : null,
  (r, it) => {
    if (!r) return null
    const { d, v } = r
    if (!v || v.bon || !(v.defauts || []).length) return { id: it.id, dessin: d, critique: v, retouche: null, erreur: r.erreur }
    return agent(retouche(it, d, v), { label: `retoucher:${it.id}`, phase: 'Retoucher', schema: SHEET, effort: 'high' })
      .then(f => ({ id: it.id, dessin: d, critique: v, retouche: f }), e => ({ id: it.id, dessin: d, critique: v, retouche: null, erreur: e.message }))
  },
)
const out = results.map((r, i) => r || { id: items[i].id, erreur: 'non rendu' })
const manque = out.filter(r => r.erreur).map(r => r.id)
if (manque.length) log(`planche(s) sans rendu complet : ${manque.join(', ')}`)
return out
