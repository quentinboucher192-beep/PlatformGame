# Reprises (états laissés par les sessions parallèles, 23 décembre)
## Voyage (poussé ff25b355)
- Lot 2 : Épingles + « Reste à faire » (essais « épingles 1 », « 2 », « reste 1 », « voyage 10 » à deux outils) — cahier docs/OUTREMONDE_VOYAGE.md
- Lot 3 : Tracer la route (`liaisons` par le générateur, game/outremonde/Route.h/.cpp calcul pur, essais « liaisons », « route 1 » à « 5 »)
- Relance à 4 200 salles 2,8–3,6 s ; limites 50 000 objets et terrain trop grand à cuire
- docs/OUTREMONDE_BESTIAIRE.md:391 : lien « ← Retour » manquant (check_links)
## Étape 2 (à pousser b50a63e)
- Boussole faite. CORDE plan : Partie::poserCorde(w, pieds, sens) bord à 24 px, 16 px de large, descente par 8 px PhysicsWorld::move, 4 à 32 cases ; refus : pas de bord/place, trop profond, sol mobile, pointes, salle gardien, Antichambre, autre forme ; Etat::cordes [x,y,h] 32 max ; UNE entité om_cordes (appliquerObjets, comme la couronne) onLadder/ladderRect ; test tous les bords du monde livré.
- CHARME plan : usage « charme », Etat::charme 36000 pas, décompte comme la Boussole dans apresPas ; Partie::charmeActif() ; compagnons branchent la parade (Role::Gardien et guard dans Compagnons.cpp) ; pret=true après.
- « boussole » dans la table FER ; planches des deux marchands à relire par un œil neuf.
## Parcours (poussé 9210a500)
- dans_la_machine : départ Mini (voir brief moteur C1) ; LevelAnalyzer ignore les formes (éclat derrière une fissure -> metadata.outremonde.passages) ; test « every passage of the world » à assouplir ; ouverture des Conduits (Mini par L'Aïeule-Racine) codée nulle part.
- convoi variante 1 non prouvée ; danger v1 ; Dash passe la cuvette de piste_elan et contre_courant 4.
## Pouvoirs (poussé 4e63205e)
- 16 leçons à écrire ; K.lecon(R) à écrire dans outremonde.py ; tirables ensuite : Triple saut et Onde style 1.
## Défis (poussé f4cf95ec)
- étals 3-5 (dette, prix en objets) ; etal : tests objets:1087/1090, essai.py:138 (deux « epicerie » s'écrasent), fiole absente après une chute hors du Seuil (cause non trouvée) ; antre_du_gardien : case de sorte « gardien ».
## Antichambre (poussé ca1ff0cb)
- test de fin de parcours (anneau -> film -> Seuil) : demande un film sans écran.

## Combat (salles des Conduits) — à reprendre
- Poussé éteint (0cfa1301) : tenir_bon, pas_un_bruit, meute, champion. Prouvés AVANT la fusion (binaires de 059c09be) : à reprouver.
- `combat_aux_conduits(K,R,batir,type,v)` n'est branché nulle part (essai : OM_ALLUME="conduits") ; un avaloir au plus par salle.
- Vraies créatures à poser : tables MEUTE_CHEF et CHAMPION ; ne pas allumer meute/champion avant.
- Champion : outremonde.py:1109 (nom « champion » vs « gardien »), test_outremonde.cpp:395/400/444/451, Outremonde.cpp:447.
- outremonde_essai.py : « 2 ÉCHECS : types, livraison 2 ; fins de salle » (type factice essai_coeur_cache plus tiré) — existe sur efea59b5.
- Moteur : cancel → tenir_bon 2,4 ; levier relancé → 4 ; relever une créature tombée → 5 ; gardienne insensible aux tirs → pas_un_bruit 4 ; pas_un_bruit 3 (colis) pas commencé.
- Signalé non traité : meute éclaircie depuis le seuil ; clé d'argent du champion sans coffre en fer ; grilles couchées dessinées d'une tuile pour deux.

## Compagnons (poussé 95d46041)
- Second compagnon (Mirage) : `CompanionRoles::start(premier, niveau, second, niveau)`, plan « Second nid », choix à la niche, apparence, insigne, sauvegarde.
- Bulle d'air d'Ondine : attend l'eau des Lacs. Flair des coffres de Pépite : à faire.

## Grand monde (poussé d12a8f86, étape 4 : index `data/outremonde/monde.json`)
- 162 tests verts chez sa session, avant la dernière fusion. Étape 5 (coutures entre fichiers) : `docs/OUTREMONDE_GRAND_MONDE.md` § 4 et § 5.
- Après toute régénération de `outremonde.json` : `python3 tools/levelgen/outremonde_monde.py`.

## Agrandissement (poussé f7b139cf)
- `docs/OUTREMONDE_CANDIDAT.md`, images `docs/media/outremonde_candidat_240.png` (244 salles, 961 preuves sur 966) et `outremonde_candidat_242.png` (recommandée : chaque type au moins deux fois, 41 passages au plus loin ; aucune preuve jouée).
- À montrer au joueur AVANT de figer. À jouer d'abord : « a save of a version » et « vif 3 » (rouge inexpliqué sur le candidat 244).
- `outremonde_essai.py` : 2 échecs (type d'essai `essai_coeur_cache` plus tiré) : c'est l'essai qu'il faut corriger.
- « serre » : objet à mettre dans le coffre en fer des Racines agrandies ; grands repères : liste « case = repère » lue avant le tirage.

## Moteur des salles
- `moteur_salles.md` et `moteur_salles.patch` (base 95d46041) : tout écrit, rien de compilé ni testé ; monte la simulation à 36 et la coopération à 19 (serveur à déployer avec le jeu). À poser après la 2.199.0.
