-- 2.166 Temps des médailles (campaignRevisions.ts putMedals, docs/online/CAMPAIGN_REVISIONS.md): the times of a
-- campaign level's medals published apart from its revisions (level editor › Propriétés › « Publier ces temps »).
-- No new revision: the same fingerprint, the same boards, the same TAS. They hold for the revision `content_hash`
-- only: a later revision (or a return to an earlier one) carries the times of its own file.
CREATE TABLE IF NOT EXISTS campaign_medals (
    level_id TEXT PRIMARY KEY REFERENCES levels(id),
    content_hash TEXT NOT NULL,
    medals TEXT NOT NULL,
    updated_by TEXT,
    updated_by_username TEXT,
    updated_at TEXT NOT NULL
);
