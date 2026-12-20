-- 2.178: the secret relics an administrator asks to open a campaign planet or level (« planet:<id> » / « level:<id> »),
-- instead of the game's numbers (ADMINISTRATION › Config). A row removed: the game's number again.
CREATE TABLE campaign_unlocks (
    key                 TEXT PRIMARY KEY,
    relics              INTEGER NOT NULL CHECK (relics BETWEEN 0 AND 999),
    updated_by          TEXT NOT NULL,
    updated_by_username TEXT NOT NULL,
    updated_at          TEXT NOT NULL
);
