-- 2.169.1 Événements (liveEvents.ts, docs/online/EVENTS.md): an « Œuf mystère » asks how many DIFFERENT campaign levels
-- to finish during it (a level finished before the event counts when finished again during it). NULL: 1, as before.
-- A column of its own: `goal` is the wandering boss's (0347's CHECKs tie it to that kind). Added, not rebuilt: no row moves.
ALTER TABLE live_events ADD COLUMN egg_levels INTEGER CHECK (egg_levels IS NULL OR (kind = 'mystery_egg' AND egg_levels BETWEEN 1 AND 50));
