-- Temps des médailles tirés des meilleures courses de la machine (cosmic_tas, ANY_PERCENT, sans mort), publiés à part
-- comme PUT /admin/campaign/{levelId}/medals (2.166) : même empreinte, mêmes classements, mêmes TAS. Platine (sans mort)
-- 1,6 fois le temps de la machine, or 2,2 fois, argent 3,2 fois, arrondis aux 5 s supérieures. Chaque ligne ne vaut que
-- si la révision en ligne est celle sur laquelle la machine a couru (sinon rien n'est écrit).

-- glacior_03 : machine 117.858 s
INSERT INTO campaign_medals (level_id, content_hash, medals, updated_by, updated_by_username, updated_at)
SELECT id, content_hash, '{"bronze":{},"silver":{"maxTime":380},"gold":{"maxTime":260},"platinum":{"maxTime":190,"maxDeaths":0}}', NULL, 'cosmic_tas', strftime('%Y-%m-%dT%H:%M:%fZ', 'now') FROM levels
WHERE id = 'glacior_03' AND content_hash = '2229c81cd5c45d6443e978cf8e18bca342a4f8c1f0b31a0a8a34225280763c7f'
ON CONFLICT(level_id) DO UPDATE SET content_hash = excluded.content_hash, medals = excluded.medals, updated_by = excluded.updated_by,
  updated_by_username = excluded.updated_by_username, updated_at = excluded.updated_at;

-- pyralis_01 : machine 148.983 s
INSERT INTO campaign_medals (level_id, content_hash, medals, updated_by, updated_by_username, updated_at)
SELECT id, content_hash, '{"bronze":{},"silver":{"maxTime":480},"gold":{"maxTime":330},"platinum":{"maxTime":240,"maxDeaths":0}}', NULL, 'cosmic_tas', strftime('%Y-%m-%dT%H:%M:%fZ', 'now') FROM levels
WHERE id = 'pyralis_01' AND content_hash = 'd3fe6dfc063731f304943650e2ca34ea05cb8250a2a286d01ff73bf0bbc9377b'
ON CONFLICT(level_id) DO UPDATE SET content_hash = excluded.content_hash, medals = excluded.medals, updated_by = excluded.updated_by,
  updated_by_username = excluded.updated_by_username, updated_at = excluded.updated_at;

-- pyralis_04 : machine 102.833 s
INSERT INTO campaign_medals (level_id, content_hash, medals, updated_by, updated_by_username, updated_at)
SELECT id, content_hash, '{"bronze":{},"silver":{"maxTime":330},"gold":{"maxTime":230},"platinum":{"maxTime":165,"maxDeaths":0}}', NULL, 'cosmic_tas', strftime('%Y-%m-%dT%H:%M:%fZ', 'now') FROM levels
WHERE id = 'pyralis_04' AND content_hash = '26143e018e199c8966dd04bbf4db6e7b352fbd0da6f5ef17ec743778cc2de999'
ON CONFLICT(level_id) DO UPDATE SET content_hash = excluded.content_hash, medals = excluded.medals, updated_by = excluded.updated_by,
  updated_by_username = excluded.updated_by_username, updated_at = excluded.updated_at;

-- sylvanox_01 : machine 73.800 s
INSERT INTO campaign_medals (level_id, content_hash, medals, updated_by, updated_by_username, updated_at)
SELECT id, content_hash, '{"bronze":{},"silver":{"maxTime":240},"gold":{"maxTime":165},"platinum":{"maxTime":120,"maxDeaths":0}}', NULL, 'cosmic_tas', strftime('%Y-%m-%dT%H:%M:%fZ', 'now') FROM levels
WHERE id = 'sylvanox_01' AND content_hash = '009457c9be13209b7c5c34a5c3a35795a6ac3e28fb1c9c7e2f5fd1becfe49fba'
ON CONFLICT(level_id) DO UPDATE SET content_hash = excluded.content_hash, medals = excluded.medals, updated_by = excluded.updated_by,
  updated_by_username = excluded.updated_by_username, updated_at = excluded.updated_at;

-- sylvanox_03 : machine 78.308 s
INSERT INTO campaign_medals (level_id, content_hash, medals, updated_by, updated_by_username, updated_at)
SELECT id, content_hash, '{"bronze":{},"silver":{"maxTime":255},"gold":{"maxTime":175},"platinum":{"maxTime":130,"maxDeaths":0}}', NULL, 'cosmic_tas', strftime('%Y-%m-%dT%H:%M:%fZ', 'now') FROM levels
WHERE id = 'sylvanox_03' AND content_hash = '19d30d77726e794369cf708ec5de497c3740ed76bd473e086b60b0ae03cdee74'
ON CONFLICT(level_id) DO UPDATE SET content_hash = excluded.content_hash, medals = excluded.medals, updated_by = excluded.updated_by,
  updated_by_username = excluded.updated_by_username, updated_at = excluded.updated_at;
