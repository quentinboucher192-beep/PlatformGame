-- Site de gestion, étape 4 (2.151, docs/online/API_KEYS.md, docs/online/SITE.md): the API keys of the
-- administrators (« Clés API et outil »), the comments under an asset (« Avis ») and their screenshots.
--
-- A key is `cpk_` + 32 random bytes (base64url), shown once at its creation; only its SHA-256 (hex) is stored,
-- with its last 4 characters (to show `cpk_••••3f2a`). Every use re-checks that its owner is still an active
-- administrator whose role allows the right asked (apiKeys.ts): a key never does more than its owner's role.
-- The keys are never part of a backup (backups.ts EXCLUDED_TABLES): a restored copy must never bring back a key
-- revoked since.

CREATE TABLE api_keys (
  id TEXT PRIMARY KEY,                 -- random UUID: names the key in the routes and the Journal (never the key itself)
  player_id TEXT NOT NULL REFERENCES players(id) ON DELETE CASCADE,
  name TEXT NOT NULL,                  -- 1 to 60 characters, chosen by its owner
  key_hash TEXT NOT NULL UNIQUE,       -- hex SHA-256 of the key
  last4 TEXT NOT NULL,                 -- its last 4 characters
  rights TEXT NOT NULL,                -- JSON array, among "read", "comment", "propose", "publish"
  created_at TEXT NOT NULL,
  expires_at TEXT NOT NULL,            -- 30 days, 90 days or 1 year after its creation
  last_used_at TEXT,                   -- written at most once a minute
  revoked_at TEXT
);
CREATE INDEX idx_api_keys_player ON api_keys (player_id, created_at);

-- The Journal's « utilisation refusée » (admin_key_refused): at most one entry per key and per reason per hour.
CREATE TABLE api_key_refusals (
  key_id TEXT NOT NULL REFERENCES api_keys(id) ON DELETE CASCADE,
  reason TEXT NOT NULL,                -- right, expired, revoked, role
  logged_at TEXT NOT NULL,
  PRIMARY KEY (key_id, reason)
);

-- A comment under an asset (the sheet's « Avis »): by an administrator on the site, or through one of their keys
-- (« Automatique »). Plain text; replies one level deep (parent_id names a comment without a parent). A comment
-- never changes the status of a revision.
CREATE TABLE asset_comments (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  path TEXT NOT NULL,                  -- the asset's path in the pack
  parent_id INTEGER REFERENCES asset_comments(id) ON DELETE CASCADE,
  revision_id INTEGER REFERENCES asset_overrides(id) ON DELETE SET NULL,
  text TEXT NOT NULL,                  -- 1 to 4000 characters
  author_id TEXT REFERENCES players(id) ON DELETE SET NULL,
  author_username TEXT NOT NULL,       -- kept when the account is gone
  key_id TEXT,                         -- the key it came through (no foreign key: the keys are not backed up)
  key_name TEXT,                       -- its name then
  created_at TEXT NOT NULL
);
CREATE INDEX idx_asset_comments_path ON asset_comments (path, created_at);
CREATE INDEX idx_asset_comments_parent ON asset_comments (parent_id);

-- A screenshot of a comment (4 at most per comment): a PNG checked by the server (pngCheck.ts, 2 MB and
-- 3840 × 2160 at most), kept in R2 under its own hash (`assetcomments/<sha256>.png`), served only to a site
-- session or a key with the right « read ». Uploaded first (comment_id NULL), then attached to the comment its
-- uploader posts; one never attached is deleted by the daily maintenance after a day.
CREATE TABLE asset_comment_images (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  comment_id INTEGER REFERENCES asset_comments(id) ON DELETE CASCADE,
  position INTEGER NOT NULL DEFAULT 0,
  sha256 TEXT NOT NULL,
  r2_key TEXT NOT NULL,                -- assetcomments/<sha256>.png
  bytes INTEGER NOT NULL,
  width INTEGER NOT NULL,
  height INTEGER NOT NULL,
  uploaded_by TEXT REFERENCES players(id) ON DELETE CASCADE,
  key_id TEXT,
  created_at TEXT NOT NULL
);
CREATE INDEX idx_asset_comment_images_comment ON asset_comment_images (comment_id, position);
CREATE INDEX idx_asset_comment_images_orphans ON asset_comment_images (created_at) WHERE comment_id IS NULL;
CREATE INDEX idx_asset_comment_images_sha ON asset_comment_images (sha256);
