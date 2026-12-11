-- docs/RAIDS.md §52: a raid event is no longer « cancelled » but DELETED, with everything that depends on it
-- (ADMINISTRATION › Raids › « Supprimer l'événement », DELETE /admin/raids/{id}; a clan raid cancelled by its organizer,
-- DELETE /raids/events/{id}: raids.ts deleteEvent). `raid_events.cancelled_at` stays (NULL): nothing sets it any more.
--
-- The events cancelled before are deleted the same way, since nothing else depends on them:
--   * the tables that reference raid_events follow by their ON DELETE CASCADE (entries, registrations, invitations,
--     reminders sent, instances and their reports, placements, objectives, contributions, fights, the heart, the
--     world's journal, spectators, reviews, the Horloger's missions); a cancelled event never had an official result
--     (raid_event_results: frozen only for an event neither cancelled nor before its end, raidWorld.ts closable);
--   * the two tables without a foreign key to it are emptied first (raid_zone_completions, raid_zone_contributions);
--   * a catch-up session of a cancelled event (none can be opened: raidWorld.ts adminCatchup refuses) would go with it;
--   * the rewards already granted stay: raid_reward_grants, player_won_rewards and raid_clan_titles have no foreign key
--     to the event and are not touched.
-- The notifications that linked to them stay readable; the game no longer offers to open the event (notifications.ts:
-- `event_gone`).

DELETE FROM raid_zone_contributions WHERE event_id IN (
    SELECT id FROM raid_events WHERE cancelled_at IS NOT NULL
    UNION SELECT c.id FROM raid_events c JOIN raid_events o ON o.id = c.catchup_of WHERE o.cancelled_at IS NOT NULL);

DELETE FROM raid_zone_completions WHERE event_id IN (
    SELECT id FROM raid_events WHERE cancelled_at IS NOT NULL
    UNION SELECT c.id FROM raid_events c JOIN raid_events o ON o.id = c.catchup_of WHERE o.cancelled_at IS NOT NULL);

DELETE FROM raid_events WHERE catchup_of IN (SELECT id FROM raid_events WHERE cancelled_at IS NOT NULL);

DELETE FROM raid_events WHERE cancelled_at IS NOT NULL;
