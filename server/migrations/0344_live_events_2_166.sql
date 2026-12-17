-- 2.166 Événements (liveEvents.ts, docs/online/EVENTS.md): three more kinds of events.
--   eclipse         « Éclipse » over one campaign planet (`planet`), ambiance 'eclipse'; its optional cosmetic is won
--                   with a verified run of a level of that planet received during it.
--   comet           « Comète rare »: each verified campaign run received during it draws (server RNG) a fragment with
--                   probability `drop_chance`, `daily_cap` fragments per player and UTC day at most; `fragments_needed`
--                   fragments win `reward_cosmetic` (required).
--   wandering_boss  « Boss errant »: a community goal, `goal` verified victories over the level `level_id` where `boss`
--                   is fought; once reached, every player with a victory wins the cosmetic.
--
-- SQLite cannot change a CHECK constraint: live_events is rebuilt, every row copied unchanged.

PRAGMA defer_foreign_keys = true;

CREATE TABLE live_events_new (
    id                TEXT PRIMARY KEY,
    kind              TEXT NOT NULL CHECK (kind IN ('star_shower', 'bonus_weekend', 'festival', 'eclipse', 'comet', 'wandering_boss')),
    title_fr          TEXT NOT NULL,
    title_en          TEXT NOT NULL DEFAULT '',
    body_fr           TEXT NOT NULL DEFAULT '',
    body_en           TEXT NOT NULL DEFAULT '',
    starts_at         TEXT NOT NULL,
    ends_at           TEXT NOT NULL,
    lumen_multiplier  INTEGER NOT NULL DEFAULT 1 CHECK (lumen_multiplier BETWEEN 1 AND 3),
    reward_multiplier INTEGER NOT NULL DEFAULT 1 CHECK (reward_multiplier BETWEEN 1 AND 3),
    ambiance          TEXT NOT NULL DEFAULT '' CHECK (ambiance IN ('', 'shooting_stars', 'snow', 'shadows', 'fireworks', 'eclipse')),
    reward_cosmetic   TEXT,
    stopped_at        TEXT,
    created_by        TEXT REFERENCES players (id) ON DELETE SET NULL,
    created_at        TEXT NOT NULL,
    updated_at        TEXT NOT NULL,
    planet            TEXT,
    drop_chance       REAL CHECK (drop_chance IS NULL OR drop_chance BETWEEN 0.01 AND 1),
    daily_cap         INTEGER CHECK (daily_cap IS NULL OR daily_cap BETWEEN 1 AND 20),
    fragments_needed  INTEGER CHECK (fragments_needed IS NULL OR fragments_needed BETWEEN 1 AND 100),
    boss              TEXT,
    level_id          TEXT,
    goal              INTEGER CHECK (goal IS NULL OR goal BETWEEN 1 AND 1000000),
    CHECK ((kind = 'eclipse') = (planet IS NOT NULL)),
    CHECK ((kind = 'comet') = (drop_chance IS NOT NULL AND daily_cap IS NOT NULL AND fragments_needed IS NOT NULL)),
    CHECK (kind = 'comet' OR (drop_chance IS NULL AND daily_cap IS NULL AND fragments_needed IS NULL)),
    CHECK (kind <> 'comet' OR reward_cosmetic IS NOT NULL),
    CHECK ((kind = 'wandering_boss') = (boss IS NOT NULL AND level_id IS NOT NULL AND goal IS NOT NULL)),
    CHECK (kind = 'wandering_boss' OR (boss IS NULL AND level_id IS NULL AND goal IS NULL))
);
INSERT INTO live_events_new (id, kind, title_fr, title_en, body_fr, body_en, starts_at, ends_at, lumen_multiplier, reward_multiplier, ambiance,
    reward_cosmetic, stopped_at, created_by, created_at, updated_at)
SELECT id, kind, title_fr, title_en, body_fr, body_en, starts_at, ends_at, lumen_multiplier, reward_multiplier, ambiance,
    reward_cosmetic, stopped_at, created_by, created_at, updated_at FROM live_events;
DROP TABLE live_events;
ALTER TABLE live_events_new RENAME TO live_events;
CREATE INDEX live_events_ends ON live_events (ends_at);

-- The comets' draws: one row per event, player and run (attempt_id: a run counted in several categories, or received
-- twice, is drawn once), the UTC day the run was received (the daily cap) and whether it gave a fragment.
CREATE TABLE live_event_runs (
    event_id   TEXT NOT NULL REFERENCES live_events (id) ON DELETE CASCADE,
    player_id  TEXT NOT NULL REFERENCES players (id) ON DELETE CASCADE,
    attempt_id TEXT NOT NULL,
    day        TEXT NOT NULL,
    fragment   INTEGER NOT NULL CHECK (fragment IN (0, 1)),
    drawn_at   TEXT NOT NULL,
    PRIMARY KEY (event_id, player_id, attempt_id)
);

-- A wandering boss counts the verified runs of one level received during the event.
CREATE INDEX records_level_received ON records (level_id, created_at);
