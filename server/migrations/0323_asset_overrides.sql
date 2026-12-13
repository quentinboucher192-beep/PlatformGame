-- Site de gestion, étape 2 (2.149, docs/online/SITE.md « Textures remplacées »): the textures of the
-- asset pack (PNG files of type "image") replaced online by an administrator from the site.
--
-- A revision is one PNG imported for one path of the pack: numbered 1, 2, 3… per path (0 is the
-- original shipped with the game, never stored here). Its life: proposed → published → retired;
-- or rejected. A trial (an administrator sees a revision in their own game only) is a row of
-- asset_override_trials beside it: the API calls such a revision « trial ». Only a published
-- revision, or a trial of the calling administrator, is ever served to the game; a rejected one never.
--
-- The PNG is checked by the server before anything is stored (assetOverrides.ts, pngCheck.ts), then
-- kept in R2 under its own hash, `assetoverrides/<sha256>.png` (the same bytes for two paths are kept
-- once). Display only: the deterministic simulation never reads a replaced file, and a path the
-- manifest marks `locked` (read by the simulation or the replays) is refused.
--
-- The rows and their R2 files are part of the server's backups (backups.ts saves every table it does not
-- exclude and every R2 prefix but releases/, backups/, imports/, assetpacks/). The counter
-- asset_override_state is not: it only grows, and an import raises it.

CREATE TABLE asset_overrides (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  path TEXT NOT NULL,                  -- the asset's path in the pack (e.g. sprites/player/nova.png)
  revision INTEGER NOT NULL CHECK (revision >= 1),
  status TEXT NOT NULL DEFAULT 'proposed' CHECK (status IN ('proposed', 'published', 'retired', 'rejected')),
  sha256 TEXT NOT NULL,                -- hex SHA-256 of the PNG
  r2_key TEXT NOT NULL,                -- assetoverrides/<sha256>.png
  bytes INTEGER NOT NULL,
  crc32 INTEGER NOT NULL,              -- of the PNG (a folder's ZIP holds the published version)
  width INTEGER NOT NULL,
  height INTEGER NOT NULL,
  base_sha256 TEXT NOT NULL,           -- SHA-256 of the original in the pack the administrator replaced
  pack_sha256 TEXT NOT NULL,           -- that pack
  game_version TEXT NOT NULL,          -- its game version
  checks TEXT NOT NULL,                -- JSON: the server's checks of the file, as the site shows them
  created_at TEXT NOT NULL,
  created_by TEXT REFERENCES players(id) ON DELETE SET NULL,
  created_by_username TEXT NOT NULL,   -- kept when the account is gone
  published_at TEXT,                   -- the last time it was published
  published_by TEXT REFERENCES players(id) ON DELETE SET NULL,
  published_by_username TEXT,
  decided_at TEXT,                     -- rejected, or retired (another published, or back to the original)
  decided_by TEXT REFERENCES players(id) ON DELETE SET NULL,
  decided_by_username TEXT,
  UNIQUE (path, revision)
);
-- One published revision per path at most.
CREATE UNIQUE INDEX idx_asset_overrides_published ON asset_overrides (path) WHERE status = 'published';
CREATE INDEX idx_asset_overrides_status ON asset_overrides (status, path);
CREATE INDEX idx_asset_overrides_sha ON asset_overrides (sha256);

-- An administrator trying a revision in their own game: one per administrator and per path.
CREATE TABLE asset_override_trials (
  player_id TEXT NOT NULL REFERENCES players(id) ON DELETE CASCADE,
  path TEXT NOT NULL,
  revision_id INTEGER NOT NULL REFERENCES asset_overrides(id) ON DELETE CASCADE,
  created_at TEXT NOT NULL,
  PRIMARY KEY (player_id, path)
);
CREATE INDEX idx_asset_override_trials_revision ON asset_override_trials (revision_id);
CREATE INDEX idx_asset_override_trials_path ON asset_override_trials (path);

-- The global counter « generation » (GET /social/unread: assetsGeneration): raised by every change of a
-- live set (a publication, a trial set or ended, a return to the original, a backup imported). A game that
-- sees it differ from the last one it saw reads GET /assets/overrides again.
CREATE TABLE asset_override_state (
  id INTEGER PRIMARY KEY CHECK (id = 1),
  generation INTEGER NOT NULL,
  updated_at TEXT NOT NULL
);
INSERT INTO asset_override_state (id, generation, updated_at) VALUES (1, 0, '2026-12-13T00:00:00.000Z');
