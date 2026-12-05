-- 2.121: the rooms of the cooperation (docs/COOP.md § 14, coop.ts, coopRooms.ts).
--
-- coop_invitations: ONE invitation per room and invited player. Inviting again refreshes it (its
-- date, its notification), never adds a second one; the host cancels it (status 'cancelled': the
-- invited player no longer sees it, the room no longer lets them in with it). « Invitations reçues »
-- (GET /coop/invitations) reads this table, no longer the notifications.
CREATE TABLE coop_invitations (
    room_id    TEXT NOT NULL,
    player_id  TEXT NOT NULL REFERENCES players (id) ON DELETE CASCADE,
    host_id    TEXT NOT NULL REFERENCES players (id) ON DELETE CASCADE,
    level_id   TEXT NOT NULL,
    title      TEXT NOT NULL,
    status     TEXT NOT NULL DEFAULT 'pending' CHECK (status IN ('pending', 'cancelled')),
    created_at TEXT NOT NULL,
    updated_at TEXT NOT NULL,
    PRIMARY KEY (room_id, player_id)
);
CREATE INDEX idx_coop_invitations_player ON coop_invitations (player_id, status, updated_at);

-- coop_rooms: what the room (CoopRoom, a Durable Object that keeps its game in memory) says of itself
-- for the list of the public rooms: its host, its level, public or private, who sits in it, whether its
-- game started. Written by the room only (at its creation, at each change of its seats, of its
-- visibility, at its start, and every 30 s while somebody is connected: `seen_at`); a room silent for
-- 90 s is never listed (its object went away). The list never shows a room to a player blocked by one of
-- its players, or who blocked one of them.
CREATE TABLE coop_rooms (
    id          TEXT PRIMARY KEY,
    host_id     TEXT NOT NULL REFERENCES players (id) ON DELETE CASCADE,
    visibility  TEXT NOT NULL DEFAULT 'private' CHECK (visibility IN ('public', 'private')),
    source      TEXT NOT NULL CHECK (source IN ('campaign', 'community')),
    level_id    TEXT NOT NULL,
    version     INTEGER,
    title       TEXT NOT NULL,
    extreme     INTEGER NOT NULL DEFAULT 0,
    members     TEXT NOT NULL DEFAULT '[]',   -- JSON array of the player ids seated now, by seat
    players     INTEGER NOT NULL DEFAULT 0,
    max_players INTEGER NOT NULL DEFAULT 3,
    started     INTEGER NOT NULL DEFAULT 0,
    created_at  TEXT NOT NULL,
    seen_at     TEXT NOT NULL,
    level_hash  TEXT,                         -- the level's fingerprint (a game with another version cannot join)
    rules       INTEGER                       -- the rules of cooperation it plays (its host's: kCoopSimulationVersion)
);
CREATE INDEX idx_coop_rooms_public ON coop_rooms (visibility, started, seen_at);
CREATE INDEX idx_coop_rooms_host ON coop_rooms (host_id);
