-- Site de gestion, étape 1 (docs/online/SITE.md): the asset packs published with the game
-- (read-only browsing on the site), the one-time login links made in the game
-- (ADMINISTRATION › Assets › « Ouvrir le site de gestion »), the site's sessions and each
-- administrator's favourite assets.
--
-- Tokens are never stored: only their SHA-256 (hex). Nothing here holds an IP address or a
-- location.

-- One row per pack published by the release script: the files of the game's assets
-- concatenated (then their thumbnails) in R2 `assetpacks/<sha256>/pack.bin`, described by
-- `assetpacks/<sha256>/manifest.json`. The current pack is the row with the latest
-- `published_at`.
CREATE TABLE asset_packs (
  sha256 TEXT PRIMARY KEY,        -- hex SHA-256 of pack.bin
  game_version TEXT NOT NULL,
  pack_key TEXT NOT NULL,         -- R2 key: assetpacks/<sha256>/pack.bin
  manifest_key TEXT NOT NULL,     -- R2 key: assetpacks/<sha256>/manifest.json
  pack_bytes INTEGER NOT NULL,
  asset_count INTEGER NOT NULL,
  published_at TEXT NOT NULL      -- ISO 8601 UTC
);

-- A login link made by an administrator in the game: single use, 5 minutes, bound to the account.
CREATE TABLE site_login_links (
  token_hash TEXT PRIMARY KEY,    -- hex SHA-256 of the token (the token itself only in the link)
  player_id TEXT NOT NULL REFERENCES players(id) ON DELETE CASCADE,
  created_at TEXT NOT NULL,
  expires_at TEXT NOT NULL,
  used_at TEXT                    -- set once, when the link opened a session
);
CREATE INDEX idx_site_login_links_player ON site_login_links (player_id, created_at);
CREATE INDEX idx_site_login_links_expires ON site_login_links (expires_at);

-- A session of the site (cookie cosmic_site, HttpOnly): 8 hours from the login, never extended.
CREATE TABLE site_sessions (
  token_hash TEXT PRIMARY KEY,    -- hex SHA-256 of the cookie's value
  player_id TEXT NOT NULL REFERENCES players(id) ON DELETE CASCADE,
  created_at TEXT NOT NULL,
  expires_at TEXT NOT NULL
);
CREATE INDEX idx_site_sessions_player ON site_sessions (player_id);
CREATE INDEX idx_site_sessions_expires ON site_sessions (expires_at);

-- An administrator's favourite assets (by their path in the pack; at most 1000 per account).
CREATE TABLE site_favorites (
  player_id TEXT NOT NULL REFERENCES players(id) ON DELETE CASCADE,
  asset_path TEXT NOT NULL,
  created_at TEXT NOT NULL,
  PRIMARY KEY (player_id, asset_path)
);
