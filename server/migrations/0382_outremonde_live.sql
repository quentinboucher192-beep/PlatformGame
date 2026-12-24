-- 2.200: the player's own progress in L'Outremonde, for the wiki's map (« Ma progression », src/outremondeLive.ts):
-- what the game last sent while it played signed in — the room Nova is in and where in it, the rooms entered and done
-- (JSON {room, at, visited, done}). Display only, read by the same player alone; checked against the server's own
-- catalogue when written and again when read. Gone with the account.
CREATE TABLE player_outremonde (
    player_id TEXT PRIMARY KEY REFERENCES players(id) ON DELETE CASCADE,
    data TEXT NOT NULL DEFAULT '{}',
    updated_at TEXT NOT NULL
);
