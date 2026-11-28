-- docs/RAIDS.md §44: a clan counts up to 100 members (clans.ts MAX_CLAN_MEMBERS: 50 before), and a world event takes
-- up to 100 registered players per clan (§41 unchanged: 56 in play at most, the others on the waiting list, in the
-- order of registration).
--
-- raid_events.clan_capacity has CHECK (clan_capacity BETWEEN 1 AND 50) (0141). SQLite changes a CHECK only by
-- rebuilding the table, and D1 always enforces foreign keys: dropping raid_events — even with defer_foreign_keys, even
-- renamed first (SQLite then rewrites its children's REFERENCES) — runs the ON DELETE CASCADE of the tables that
-- reference it: every registration, instance, report, result and review of every event would be deleted (measured on
-- a copy of the schema with data: docs/RAIDS.md §44). So nothing is rebuilt: the bound moves to a new column, checked
-- 1 to 100, which the server reads first (COALESCE(clan_slots, clan_capacity)); clan_capacity keeps a value within its
-- old bound (MIN(clan_slots, 50)) for whatever still reads it. Every row, index and foreign key stays as it is.
ALTER TABLE raid_events ADD COLUMN clan_slots INTEGER CHECK (clan_slots IS NULL OR clan_slots BETWEEN 1 AND 100);
UPDATE raid_events SET clan_slots = clan_capacity WHERE clan_slots IS NULL;
