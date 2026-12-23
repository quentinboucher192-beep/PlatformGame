# Reprise du 23 décembre

Tout est en pause, à la demande du joueur. Règles de la reprise : **une chose à la fois, une session à la fois, pas d'atelier à plusieurs agents**.

## Dans cet ordre
1. **2.198.0** : si ce n'est pas fait, lien de l'installateur (CI 51319231995), staging avec la migration 0380 **depuis 581d5f6c** (le commit du wiki, jamais ea904e4c), migration recopiée ici en `[skip ci]`, version GitHub.
2. **Wiki, lot A** : relire, puis déployer le site seul.
3. **2.199.0** : la tête de la branche réunit tout (Lacs, voyage, base, niche, boutiques, Antichambre, décors, index du monde), mais elle n'a **pas été compilée entière ni testée**.
   - compiler, corriger ; `relecture_2199.md` ;
   - Lacs : `COSMIC_WRITE_ENEMY_FORMAT=1 cosmic_tests "server keeps"` (projectiles 61 → 67), test « Outremonde registre », empreintes de `tests/test_outremonde_charge.cpp` à recalculer ;
   - tests ciblés (`outils/cibles.sh`), `tsc` et vitest du serveur, contrôles des générateurs (`outremonde_compagnons.py` et `outremonde_armures.py` jamais finis), `--i18n-audit` ;
   - `bump_version.py 2.199.0 tools/reprise/notes_2199.json`, puis `outils/redater.py . ea904e4c` ;
   - une fois en ligne : proposer les ×4 (`outils/proposer_x4.sh`). Les Lacs et les décors se redessinent à l'identique (`--scale 4 --out`) ; **`platforms_x4_192x704.png` est à proposer comme `textures/tiles/platforms.png`** et à publier par le joueur, sinon toutes les plateformes repassent en ×1.
4. **Monde agrandi** : montrer la carte au joueur, puis prouver et figer (`sessions.md`).
5. Ensuite, un chantier à la fois : moteur des salles, Boule, Cité des engrenages (`cite_pilote.txt`), deuxième vague des Racines, voyage lots 2 et 3, le reste de `sessions.md`.

## Dans ce dossier
`sessions.md` (état de chaque chantier), `relecture_2199.md`, `notes_2199.json`, `cite_pilote.txt` (consigne prête), `moteur_salles.*`, `outils/`. Un `.patch` n'est jamais appliqué sur la branche : son `.md` dit sur quel commit le poser. À supprimer quand tout est repris.
