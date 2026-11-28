-- TAS published: Les Ruines Suspendues (sylvanox_01), Any%, revision 4: 1:13.250 (73250 ms), simulation 21,
-- level version 8 (fingerprint 49d7d22c…). Found by the TAS AI (the double-jump branch, then the arena of
-- CP5 → CP6) and checked like POST /admin/tas/…/publish does (an exact replay of this level, fingerprint and
-- simulation; same time as its record; not a team or a challenge) and by the game's own replay reading (0 deaths).
-- Its two files are in the bucket under the keys below (put with the release, like an installer).
INSERT INTO tas_runs (level_id, category, revision, level_hash, level_version, sim_version, time_ms, explored, record_key, record_sha256,
    record_size, replay_key, replay_sha256, replay_size, training_ms_at_publish, explored_at_publish, published_by, published_by_username, published_at)
VALUES ('sylvanox_01', 'ANY_PERCENT', 4, '49d7d22cc13e1286a88914755e0a3151c9288ae0b6f776b8fab05647398bbb0a', 8, 21, 73250, 14135511,
    'tas/sylvanox_01/ANY_PERCENT/4-dc0aff9a7369b7c28aa2998f7f212a890cab944b640c55089650199659165061.json', 'dc0aff9a7369b7c28aa2998f7f212a890cab944b640c55089650199659165061', 9427, 'tas/sylvanox_01/ANY_PERCENT/4-b581c3ce45ae0bb57f1c6b8e4703d08f7097e716efc23ef0405f262288ee3138.cprz', 'b581c3ce45ae0bb57f1c6b8e4703d08f7097e716efc23ef0405f262288ee3138', 18570, 0, 14135511, NULL, NULL, '2026-11-28T20:10:02.000Z')
ON CONFLICT (level_id, category, revision) DO NOTHING;
