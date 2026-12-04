-- 2.121: Duo and Trio TIME boards of the levels that are not EXTRÊME (docs/COOP.md § 12, coopTimes.ts).
--
-- A team that finishes a level of the campaign (or of the community) that is not EXTRÊME is ranked by
-- its time, per team size (Duo: 2, Trio: 3), never mixed with the solo boards nor with each other. A
-- team is its exact players (team_key: their ids sorted, joined by '+'). The board is the level's
-- exact version: `o:<level>:<content hash>` (an official level, with the revisions it carried with
-- « Garder les records », as the solo boards) or `c:<community level>:<version>`. Each player confirms
-- the attempt with their own account (coop_confirms, migration 0140): the team is ranked once all did.
-- The EXTRÊME levels keep their progression boards (coop_runs).
CREATE TABLE coop_time_runs (
    id           TEXT PRIMARY KEY,
    board        TEXT NOT NULL,
    size         INTEGER NOT NULL CHECK (size IN (2, 3)),
    team_key     TEXT NOT NULL,
    attempt_id   TEXT NOT NULL UNIQUE,
    submitter_id TEXT NOT NULL REFERENCES players (id) ON DELETE CASCADE,
    mode         TEXT NOT NULL CHECK (mode IN ('online', 'lan', 'same_pc')),
    time_ms      INTEGER NOT NULL,
    status       TEXT NOT NULL DEFAULT 'PENDING' CHECK (status IN ('PENDING', 'VERIFIED', 'REJECTED')),
    revives      INTEGER,
    deaths       INTEGER,
    incomplete   INTEGER,
    reasons      TEXT,
    replay_key   TEXT,
    created_at   TEXT NOT NULL,
    verified_at  TEXT
);
CREATE INDEX idx_coop_time_runs_board ON coop_time_runs (board, size, status, time_ms);
CREATE INDEX idx_coop_time_runs_team ON coop_time_runs (team_key);

-- The players of a team's timed attempt, by seat.
CREATE TABLE coop_time_members (
    run_id    TEXT NOT NULL REFERENCES coop_time_runs (id) ON DELETE CASCADE,
    seat      INTEGER NOT NULL CHECK (seat BETWEEN 0 AND 2),
    player_id TEXT NOT NULL REFERENCES players (id) ON DELETE CASCADE,
    PRIMARY KEY (run_id, seat)
);
CREATE INDEX idx_coop_time_members_player ON coop_time_members (player_id);
