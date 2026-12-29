# Règles du projet COSMIC PLATFORMER

## Interface (à respecter sur chaque écran modifié)
- **Aucun chevauchement** : aucun texte ne doit en recouvrir un autre, déborder de son bouton,
  de son panneau ou de sa fenêtre, ni passer sous un autre élément. Mesurer avant d'écrire
  (`UIContext::fitFont`, `labelWrapped`, `text().measure`), placer les éléments les uns à la
  suite des autres, jamais à des positions « devinées ».
- Plus de captures d'écran systématiques (trop coûteuses en temps et en crédits) : le placement
  se garantit dans le code (mesures, ajustement, troncature) ; une capture seulement sur demande
  (`SDL_VIDEODRIVER=offscreen CosmicPlatformer --headless --shot N:fichier.png …`).
- Tout est en français, jouable au clavier, à la manette et à la souris.
- Tout nouveau texte passe par la traduction et reçoit son anglais dans `data/i18n/en.json`,
  textes du serveur et notes de version compris (vérifier : `--i18n-audit`, `docs/I18N.md`).
- Pas de bouton décoratif ni de données fictives : une fonction annoncée fonctionne vraiment.

## Livraison
- Livrer l'installateur Windows (artefact de la CI) **à la fin de chaque étape**.
- Pousser uniquement sur la branche de développement ; pas de pull request sans demande.

## Moteur et en ligne
- Simulation déterministe à 120 Hz : toute règle qui change le déroulement d'une partie fait
  passer `kSimulationVersion` et les empreintes de référence (`tests/test_determinism.cpp`).
  `kRankingGeneration` (dans l'empreinte des classements) ne suit que si les anciens records
  ne sont plus comparables ; un ajout qui laisse valides les anciennes parties (ex. 2.17 :
  s'accroupir) la garde, pour ne pas effacer les records. La caméra et l'affichage ne font
  pas partie de la simulation.
- Les choix du joueur pendant une partie (pouvoir remplacé…) passent par les entrées
  (`InputFrame`), jamais par l'interface seule, pour que les replays restent exacts.
- Ne jamais faire confiance aux données du client ; aucun secret dans le dépôt ni dans le jeu ;
  le jeu reste jouable sans compte et sans Internet ; localisation seulement approximative.
- Aucun liquide ne vole : tout bassin est tenu (solide ou autre bassin) sur ses côtés et tout son dessous, sauf au bord
  du niveau ou d'un monde ; dans les airs, c'est une bulle (prop `forme`) — `tests/test_liquid_containment.cpp`.
- Les niveaux de la campagne sont générés par `tools/levelgen` (ne pas les éditer à la main) :
  sceaux (`--seal-levels`), stations de pouvoirs (`--plan-stations`), notes (`--rate-levels`).
