-- Raid 2 « L'Horloger » (raidHorloger.ts, docs/HORLOGER.md): reserved to the administrators' tests while it is not complete.
-- Its worlds are branches of the Asterion format: their instances are raid_instances (branch = the world's id,
-- « horloger_<dir> »), their objectives accepted (ambushes, missions, the boss) are raid_branch_objectives (one state per
-- world for the whole event: a mission done counts once for every instance of every clan). Here, what is the Horloger's own.

-- Who did each mission (the seats of the report « mission » accepted by the instance's consensus, mapped to the players who
-- held them): the contributions say who did which mission. Once per mission and player.
CREATE TABLE horloger_mission_players (
    event_id    TEXT NOT NULL REFERENCES raid_events (id) ON DELETE CASCADE,
    world       TEXT NOT NULL,
    mission_id  TEXT NOT NULL,
    player_id   TEXT NOT NULL REFERENCES players (id) ON DELETE CASCADE,
    instance_id TEXT REFERENCES raid_instances (id) ON DELETE SET NULL,
    seat        INTEGER NOT NULL CHECK (seat BETWEEN 0 AND 7),
    accepted_at TEXT NOT NULL,
    PRIMARY KEY (event_id, world, mission_id, player_id)
);
CREATE INDEX horloger_mission_players_player ON horloger_mission_players (player_id, event_id);

-- A world repaired (every mission of it done): written once (its journal line and its notification, once).
CREATE TABLE horloger_world_repairs (
    event_id    TEXT NOT NULL REFERENCES raid_events (id) ON DELETE CASCADE,
    world       TEXT NOT NULL,
    instance_id TEXT REFERENCES raid_instances (id) ON DELETE SET NULL,
    repaired_at TEXT NOT NULL,
    PRIMARY KEY (event_id, world)
);

-- A world's boss: one health shared by every instance that fights it (ten-thousandths). One line per instance: the largest
-- part it took that its consensus accepted (MAX: a late or repeated report never lowers it nor counts twice).
CREATE TABLE horloger_boss_damage (
    event_id    TEXT NOT NULL REFERENCES raid_events (id) ON DELETE CASCADE,
    world       TEXT NOT NULL,
    instance_id TEXT NOT NULL REFERENCES raid_instances (id) ON DELETE CASCADE,
    damage      INTEGER NOT NULL CHECK (damage BETWEEN 0 AND 10000),
    tick        INTEGER NOT NULL DEFAULT 0,
    updated_at  TEXT NOT NULL,
    PRIMARY KEY (event_id, world, instance_id)
);

-- Its fall: once for every group (its objective is written into the world's state at the same time).
CREATE TABLE horloger_boss_falls (
    event_id    TEXT NOT NULL REFERENCES raid_events (id) ON DELETE CASCADE,
    world       TEXT NOT NULL,
    instance_id TEXT REFERENCES raid_instances (id) ON DELETE SET NULL,
    fallen_at   TEXT NOT NULL,
    PRIMARY KEY (event_id, world)
);
