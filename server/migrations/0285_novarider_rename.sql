-- 2.129: the owner lost access to the account « NovaRider » (the administrator of 2.40, 0072) and
-- made « NovaRiderQB27 » (09/12) on the computer they now use. Asked: the SAME account, only the
-- username changes. So the old account keeps its id and everything tied to it (records, replays,
-- achievements, rewards, creations, clan, friends, admin role, history) and takes:
--   * the username « NovaRiderQB27 »;
--   * the password of the new account (copied as its PBKDF2 hash: no secret here);
--   * no computer: its next login, from the owner's computer, binds it again (devices.ts).
-- The new, empty account is closed as a migrated account (merged_into = the old one, no login,
-- its username key freed, its computer released), and the sessions of both are revoked.
-- The old computer's latest progression copy is offered for restoration (progress_restores,
-- the 2.50 mechanism: the game backs up the local save, then merges).
-- Every statement checks the two accounts are as they were on 10/12: otherwise nothing changes.

-- 1. The password the owner knows, while the new account is still the untouched one.
UPDATE player_credentials
   SET password_hash = (SELECT password_hash FROM player_credentials WHERE player_id = '096a188d-ab9c-4d40-a010-999c4c070bf9'),
       password_salt = (SELECT password_salt FROM player_credentials WHERE player_id = '096a188d-ab9c-4d40-a010-999c4c070bf9'),
       password_iterations = (SELECT password_iterations FROM player_credentials WHERE player_id = '096a188d-ab9c-4d40-a010-999c4c070bf9'),
       failed_attempts = 0,
       locked_until = NULL,
       updated_at = strftime('%Y-%m-%dT%H:%M:%fZ', 'now')
 WHERE player_id = '2db0e000-f142-4863-8ae5-f797e0326593'
   AND EXISTS (SELECT 1 FROM player_credentials WHERE player_id = '096a188d-ab9c-4d40-a010-999c4c070bf9')
   AND EXISTS (SELECT 1 FROM players WHERE id = '096a188d-ab9c-4d40-a010-999c4c070bf9'
                 AND username_normalized = 'novariderqb27' AND closed_at IS NULL AND account_status = 'active');

-- 2. The new account closed: its username key and its computer freed.
UPDATE players
   SET account_status = 'suspended', closed_at = strftime('%Y-%m-%dT%H:%M:%fZ', 'now'),
       merged_into = '2db0e000-f142-4863-8ae5-f797e0326593', username_normalized = '~' || id, role = 'player',
       device_id = NULL, device_name = NULL, device_bound_at = NULL, device_rebind = 0, presence_state = NULL, presence_at = NULL
 WHERE id = '096a188d-ab9c-4d40-a010-999c4c070bf9'
   AND username_normalized = 'novariderqb27' AND closed_at IS NULL AND account_status = 'active'
   AND EXISTS (SELECT 1 FROM players WHERE id = '2db0e000-f142-4863-8ae5-f797e0326593' AND username_normalized = 'novarider');

-- 3. The old account under its new username, free of any computer.
UPDATE players
   SET username = 'NovaRiderQB27', username_normalized = 'novariderqb27', account_status = 'active',
       device_id = NULL, device_name = NULL, device_bound_at = NULL, device_rebind = 0, presence_state = NULL, presence_at = NULL
 WHERE id = '2db0e000-f142-4863-8ae5-f797e0326593' AND username_normalized = 'novarider'
   AND EXISTS (SELECT 1 FROM players WHERE id = '096a188d-ab9c-4d40-a010-999c4c070bf9' AND merged_into = '2db0e000-f142-4863-8ae5-f797e0326593');

-- 4. Every session of both accounts ends (the game logs in again with « NovaRiderQB27 »).
UPDATE player_sessions SET revoked_at = strftime('%Y-%m-%dT%H:%M:%fZ', 'now')
 WHERE player_id IN ('2db0e000-f142-4863-8ae5-f797e0326593', '096a188d-ab9c-4d40-a010-999c4c070bf9') AND revoked_at IS NULL
   AND EXISTS (SELECT 1 FROM players WHERE id = '2db0e000-f142-4863-8ae5-f797e0326593' AND username_normalized = 'novariderqb27');
DELETE FROM account_migration_codes WHERE player_id = '096a188d-ab9c-4d40-a010-999c4c070bf9'
   AND EXISTS (SELECT 1 FROM players WHERE id = '2db0e000-f142-4863-8ae5-f797e0326593' AND username_normalized = 'novariderqb27');

-- 5. The old computer's progression, to restore (its own copy file: kept while a restore names it).
INSERT INTO progress_restores (player_id, migration_id, from_player_id, from_username, file_key, size, sha256, summary, game_version,
                               copy_created_at, device_name, created_at, postponed_at)
SELECT player_id, 'rename-0285', player_id, 'NovaRider', file_key, size, sha256, summary, game_version, created_at, device_name,
       strftime('%Y-%m-%dT%H:%M:%fZ', 'now'), NULL
  FROM progress_copies
 WHERE player_id = '2db0e000-f142-4863-8ae5-f797e0326593'
   AND EXISTS (SELECT 1 FROM players WHERE id = '2db0e000-f142-4863-8ae5-f797e0326593' AND username_normalized = 'novariderqb27')
   AND NOT EXISTS (SELECT 1 FROM progress_restores WHERE player_id = '2db0e000-f142-4863-8ae5-f797e0326593')
 ORDER BY id DESC LIMIT 1;

-- 6. What the owner sees, and the history.
INSERT INTO notifications (id, player_id, kind, data, count, created_at)
SELECT lower(hex(randomblob(16))), '2db0e000-f142-4863-8ae5-f797e0326593', 'security',
       '{"reason":"migration_in","from_username":"NovaRider","migration_id":"rename-0285","by":"admin"'
         || CASE WHEN EXISTS (SELECT 1 FROM progress_restores WHERE player_id = '2db0e000-f142-4863-8ae5-f797e0326593' AND migration_id = 'rename-0285')
                 THEN ',"action":"progress_restore"' ELSE '' END || '}',
       1, strftime('%Y-%m-%dT%H:%M:%fZ', 'now')
 WHERE EXISTS (SELECT 1 FROM players WHERE id = '2db0e000-f142-4863-8ae5-f797e0326593' AND username_normalized = 'novariderqb27');

INSERT INTO audit_log (player_id, action, ip_hash, details, created_at)
SELECT '2db0e000-f142-4863-8ae5-f797e0326593', 'username_changed', NULL,
       '{"by":"migration 0285","from":"NovaRider","to":"NovaRiderQB27","password_from":"096a188d-ab9c-4d40-a010-999c4c070bf9","closed":"096a188d-ab9c-4d40-a010-999c4c070bf9"}',
       strftime('%Y-%m-%dT%H:%M:%fZ', 'now')
 WHERE EXISTS (SELECT 1 FROM players WHERE id = '2db0e000-f142-4863-8ae5-f797e0326593' AND username_normalized = 'novariderqb27');
