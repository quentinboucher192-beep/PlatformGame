-- ADMINISTRATION › Ennemis, « Supprimer… » (enemyDeletion.ts, docs/ENEMY_FORMAT.md § 1): an entity made online
-- deleted by an administrator. A tombstone, never an erase: its revisions (enemy_revisions), its files (R2) and its
-- row in enemy_creations stay, so that the level versions that hold it, their replays and their records still
-- verify; its id is never taken again. Deleted, it leaves the public manifest (new games no longer download it;
-- the games that have it keep it for those old versions, hidden from their lists), no definition may name it any
-- more, and the levels that held it got, in the same batch, a new version without its objects (campaign revisions:
-- level_versions; community levels: community_level_versions), their older versions untouched.
--
-- base_checked: 1 when, inside the batch, every level re-versioned was still at the version the administrator's
-- game prepared (another publication in between makes it 0, the CHECK fails and nothing of the batch is kept).
CREATE TABLE enemy_deletions (
    enemy_id            TEXT PRIMARY KEY,
    name                TEXT NOT NULL,
    deleted_by          TEXT REFERENCES players (id) ON DELETE SET NULL,
    deleted_by_username TEXT,
    deleted_at          TEXT NOT NULL,
    levels              TEXT NOT NULL DEFAULT '[]',
    base_checked        INTEGER NOT NULL DEFAULT 1 CHECK (base_checked = 1)
);
