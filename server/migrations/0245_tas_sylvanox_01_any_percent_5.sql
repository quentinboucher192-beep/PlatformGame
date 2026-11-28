-- TAS published: Les Ruines Suspendues (sylvanox_01), Any%, revision 5: 1:12.925 (72925 ms), simulation 21,
-- level version 8 (fingerprint 49d7d22c…). Found by the TAS AI (end of the level, CP5 → finish) and checked like
-- POST /admin/tas/…/publish does (an exact replay of this level, fingerprint and simulation; same time as its record;
-- not a team or a challenge) and by the game's own replay reading (0 deaths). Its two files are in the bucket under
-- the keys below (put with the release, like an installer).
INSERT INTO tas_runs (level_id, category, revision, level_hash, level_version, sim_version, time_ms, explored, record_key, record_sha256,
    record_size, replay_key, replay_sha256, replay_size, training_ms_at_publish, explored_at_publish, published_by, published_by_username, published_at)
VALUES ('sylvanox_01', 'ANY_PERCENT', 5, '49d7d22cc13e1286a88914755e0a3151c9288ae0b6f776b8fab05647398bbb0a', 8, 21, 72925, 20300699,
    'tas/sylvanox_01/ANY_PERCENT/5-c1cb74b8941b69e0e9d1c2a32147404faf711ec40a992dbfd652f4abfb989585.json', 'c1cb74b8941b69e0e9d1c2a32147404faf711ec40a992dbfd652f4abfb989585', 9398, 'tas/sylvanox_01/ANY_PERCENT/5-f801d3ea9a5b4cf7383b2febb2a1329e2bec27ab2ae59f6c7c65c744f8993287.cprz', 'f801d3ea9a5b4cf7383b2febb2a1329e2bec27ab2ae59f6c7c65c744f8993287', 18494, 0, 20300699, NULL, NULL, '2026-11-28T21:33:30.000Z')
ON CONFLICT (level_id, category, revision) DO NOTHING;
