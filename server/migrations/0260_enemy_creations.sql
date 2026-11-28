-- ADMINISTRATION › Ennemis: the entities made by an administrator (« Créer », « Dupliquer », « Importer »,
-- enemyRevisions.ts, docs/ENEMY_FORMAT.md). Published online first, then downloaded by every game (the public
-- manifest GET /enemies/revisions lists them with their animation and sheet).
--
-- An entity made online has the revisions of a native (enemy_revisions: revision 1 is its creation; an import
-- « Remplacer », « Modifier le code » or its editor's « Publier… » add the next one), and its own row here: its
-- id is never a native's and never taken twice (the PRIMARY KEY, inside the publication's batch).
CREATE TABLE enemy_creations (
    enemy_id            TEXT PRIMARY KEY,
    name                TEXT NOT NULL,
    origin              TEXT NOT NULL CHECK (origin IN ('new', 'duplicate', 'import')),
    created_by          TEXT REFERENCES players (id) ON DELETE SET NULL,
    created_by_username TEXT,
    created_at          TEXT NOT NULL
);

-- Their animations and sheets, kept in the private R2 bucket (enemy-assets/<path>) and served by the Worker.
-- The path is the game's asset path, named after the entity and the first 12 hex digits of the file's SHA-256
-- (animations/online/<id>_<sha12>.json, sprites/enemies/online/<id>_<sha12>.png): a file is never replaced, an
-- older revision keeps the files it was published with. An animation names its sheet (`texture`).
CREATE TABLE enemy_assets (
    path        TEXT PRIMARY KEY,
    enemy_id    TEXT NOT NULL,
    kind        TEXT NOT NULL CHECK (kind IN ('animation', 'sprite')),
    file_key    TEXT NOT NULL,
    file_sha256 TEXT NOT NULL,
    file_size   INTEGER NOT NULL,
    texture     TEXT,
    created_at  TEXT NOT NULL
);
CREATE INDEX enemy_assets_by_enemy ON enemy_assets (enemy_id);

-- The animation each revision plays (the manifest gives it, so that a game knows which files to download
-- with it). NULL for the revisions published before.
ALTER TABLE enemy_revisions ADD COLUMN animation TEXT;
