-- Watching a friend in a raid or an online coop room (server/src/spectateRooms.ts, docs/online/API.md §8.7 ter).
--
-- The server finds the raid instance a friend plays in from the seats its relay writes (`raid_instance_members`,
-- written by the CoopRoom), by player: « Regarder » in SOCIAL › Amis and each renewal of a spectator's watch key ask
-- it. The table was only ever read by instance (its primary key); this index reads it by player. Nothing new is
-- stored: who watches is never written anywhere.
CREATE INDEX IF NOT EXISTS idx_raid_instance_members_player ON raid_instance_members (player_id, left_at);
