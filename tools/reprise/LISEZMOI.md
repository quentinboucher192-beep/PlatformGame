# Reprise du 23 décembre

Tout est en pause, à la demande du joueur. Règles de la reprise : **une chose à la fois, une session à la fois, pas d'atelier à plusieurs agents**.

## Dans cet ordre
1. **2.198.0 : FAIT** (installateur, staging avec la migration 0380, version GitHub). Linux et serveur verts ; sous Windows, 2 044 tests sur 2 045 : l'échec est expliqué dans `relecture_2199.md`, sa correction est la **première chose à faire** dans la 2.199.0.
2. **Wiki, lot A** : relire, puis déployer le site seul.
3. **2.199.0** : la tête de la branche réunit tout (Lacs, voyage, base, niche, boutiques, Antichambre, décors, index du monde), mais elle n'a **pas été compilée entière ni testée**.
   - l'écart entre Windows et Linux (une ligne d'`Easing.cpp`), puis compiler, corriger ; les 6 échecs déjà connus et les remarques de `relecture_2199.md` ;
   - Lacs : `COSMIC_WRITE_ENEMY_FORMAT=1 cosmic_tests "server keeps"` (projectiles 61 → 67), test « Outremonde registre », empreintes de `tests/test_outremonde_charge.cpp` à recalculer ;
   - tests ciblés (`outils/cibles.sh`), `tsc` et vitest du serveur, contrôles des générateurs (`outremonde_compagnons.py` et `outremonde_armures.py` jamais finis), `--i18n-audit` ;
   - `bump_version.py 2.199.0 tools/reprise/notes_2199.json`, puis `outils/redater.py . ea904e4c` ;
   - une fois en ligne : proposer les ×4 (`outils/proposer_x4.sh`). Les Lacs et les décors se redessinent à l'identique (`--scale 4 --out`) ; **`platforms_x4_192x704.png` est à proposer comme `textures/tiles/platforms.png`** et à publier par le joueur, sinon toutes les plateformes repassent en ×1.
4. **Monde agrandi** : montrer la carte au joueur, puis prouver et figer (`sessions.md`).
5. Ensuite, un chantier à la fois : moteur des salles, Cité des engrenages (`cite_pilote.txt`), deuxième vague des Racines, voyage lots 2 et 3, le reste de `sessions.md`. (la Boule est posée sur la branche, 2.233)

## Dans ce dossier
`sessions.md` (état de chaque chantier), `relecture_2199.md`, `notes_2199.json`, `cite_pilote.txt` (consigne prête), `moteur_salles.*`, `outils/`. Un `.patch` n'est jamais appliqué sur la branche : son `.md` dit sur quel commit le poser. À supprimer quand tout est repris.
