-- 2.168 Événements (liveEvents.ts, docs/online/EVENTS.md): « Œuf mystère » (mystery_egg). A player with a VERIFIED
-- campaign run received during the event wins its egg, a companion of the game (docs/COMPANION.md: the mirage), kept for
-- good in player_won_rewards like a festival's cosmetic: challenge_id « event:<id> », reward_kind 'companion' (new),
-- reward_ref the species. The event gives no cosmetic (reward_cosmetic NULL).
--
-- SQLite cannot change a CHECK constraint: live_events and player_won_rewards are rebuilt, every row copied unchanged.
--   * Dropping live_events would empty live_event_runs (ON DELETE CASCADE: D1 keeps the foreign keys on, and a deferred
--     check does not stop a cascade): its rows are kept aside, then put back.
--   * The trigger challenges_have_results (0117) reads player_won_rewards, and a table is not renamed while a trigger
--     names a missing one: the trigger is dropped first and created again at the end, the same.

PRAGMA defer_foreign_keys = true;

DROP TRIGGER IF EXISTS challenges_have_results;
CREATE TABLE live_event_runs_kept AS SELECT event_id, player_id, attempt_id, day, fragment, drawn_at FROM live_event_runs;

CREATE TABLE live_events_new (
    id                TEXT PRIMARY KEY,
    kind              TEXT NOT NULL CHECK (kind IN ('star_shower', 'bonus_weekend', 'festival', 'eclipse', 'comet', 'wandering_boss', 'mystery_egg')),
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
    CHECK (kind = 'wandering_boss' OR (boss IS NULL AND level_id IS NULL AND goal IS NULL)),
    CHECK (kind <> 'mystery_egg' OR reward_cosmetic IS NULL)
);
INSERT INTO live_events_new (id, kind, title_fr, title_en, body_fr, body_en, starts_at, ends_at, lumen_multiplier, reward_multiplier, ambiance,
    reward_cosmetic, stopped_at, created_by, created_at, updated_at, planet, drop_chance, daily_cap, fragments_needed, boss, level_id, goal)
SELECT id, kind, title_fr, title_en, body_fr, body_en, starts_at, ends_at, lumen_multiplier, reward_multiplier, ambiance,
    reward_cosmetic, stopped_at, created_by, created_at, updated_at, planet, drop_chance, daily_cap, fragments_needed, boss, level_id, goal
FROM live_events;
DROP TABLE live_events;
ALTER TABLE live_events_new RENAME TO live_events;
CREATE INDEX live_events_ends ON live_events (ends_at);

DELETE FROM live_event_runs;
INSERT INTO live_event_runs (event_id, player_id, attempt_id, day, fragment, drawn_at)
SELECT event_id, player_id, attempt_id, day, fragment, drawn_at FROM live_event_runs_kept;
DROP TABLE live_event_runs_kept;

CREATE TABLE player_won_rewards_new (
    player_id    TEXT NOT NULL REFERENCES players (id) ON DELETE CASCADE,
    challenge_id TEXT NOT NULL,
    reward_kind  TEXT NOT NULL CHECK (reward_kind IN ('item', 'title', 'suit', 'trail', 'frame', 'victory', 'companion')),
    reward_ref   TEXT NOT NULL,
    granted_at   TEXT NOT NULL,
    PRIMARY KEY (player_id, challenge_id, reward_kind, reward_ref)
);
INSERT INTO player_won_rewards_new (player_id, challenge_id, reward_kind, reward_ref, granted_at)
SELECT player_id, challenge_id, reward_kind, reward_ref, granted_at FROM player_won_rewards;
DROP TABLE player_won_rewards;
ALTER TABLE player_won_rewards_new RENAME TO player_won_rewards;
CREATE INDEX player_won_rewards_challenge ON player_won_rewards (challenge_id, granted_at);
CREATE INDEX player_won_rewards_ref ON player_won_rewards (reward_kind, reward_ref);

CREATE TRIGGER challenges_have_results
BEFORE UPDATE OF id, kind, period, date, end_date, source, level_source, level_id, level_version, level_hash, level_title, hearts,
    slots, powers, stations, checkpoints, rules_hash, silver_ms, gold_ms, gold_no_damage, objective, bronze_progress, silver_progress,
    replaced_title ON challenges
WHEN OLD.date <= date('now')
    AND (EXISTS (SELECT 1 FROM challenge_runs WHERE challenge_id = OLD.id)
      OR EXISTS (SELECT 1 FROM challenge_attempts WHERE challenge_id = OLD.id)
      OR EXISTS (SELECT 1 FROM player_won_rewards WHERE challenge_id = OLD.id)
      OR EXISTS (SELECT 1 FROM challenge_reward_grants WHERE challenge_id = OLD.id))
BEGIN
    SELECT RAISE(ABORT, 'challenge has results: it cannot change');
END;
