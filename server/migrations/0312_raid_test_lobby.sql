-- 2.144 (raidTests.ts, docs/RAIDS.md « Tester avec des joueurs invités »): the lobby of an administrator's test.
--
-- A test now exists from the first invitation sent from its settings (before « Lancer »): its invited players accept,
-- wait in its lobby and all start with the administrator at step 0. started_at: when the administrator launched it
-- (NULL: still in its lobby). active_at: the administrator's last sign of life while it waits in its lobby (its settings
-- polled): a lobby left alone 30 minutes ends (raidTests.ts LOBBY_TTL_MS). The tests open before this migration were
-- started at their creation (the administrator started them at once). config_rev: the revision of its settings (raised by
-- each change in its lobby; its relay's level id « raid_test:<rev> », checked by every game at its GO).
ALTER TABLE raid_tests ADD COLUMN started_at TEXT;
ALTER TABLE raid_tests ADD COLUMN active_at TEXT;
UPDATE raid_tests SET started_at = created_at WHERE status = 'open';
ALTER TABLE raid_tests ADD COLUMN config_rev INTEGER NOT NULL DEFAULT 0;
