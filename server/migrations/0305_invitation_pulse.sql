-- Invitations told within seconds, even during a run (docs/RAIDS.md « Tester avec des joueurs invités »,
-- docs/COOP.md « Salons en ligne »).
--
-- players.invited_at: the last time someone invited this player (a test of a raid, a coop room, a clan's
-- raid in common, a call to register). GET /api/v1/invitations/pulse gives it back from the session's own
-- row (the read that checks the token, nothing more): the game asks every few seconds and, when it
-- changed, fetches its invitations at once.
--
-- raid_test_invitations.seen_at: when the invited player's game first received the invitation (its
-- answer window, its banner): the administrator sees « reçue par son jeu » instead of « en attente ».
ALTER TABLE players ADD COLUMN invited_at TEXT;
ALTER TABLE raid_test_invitations ADD COLUMN seen_at TEXT;
