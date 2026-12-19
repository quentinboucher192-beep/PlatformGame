-- Éditeur du site de gestion (siteEditor.ts, docs/online/SITE.md « Éditeur ») : un niveau de la campagne ou une entité
-- modifié sur le site est mis en file ici, avec le choix des records. Le jeu de l'administrateur qui l'a demandé (même
-- compte, ADMINISTRATION) le publie : lui seul calcule l'empreinte classée, le manifeste et les étapes de la campagne
-- (sceaux, stations, note), puis passe par les routes de publication habituelles (campaignRevisions.ts,
-- enemyRevisions.ts), qui revérifient tout. Le fichier est dans le bucket privé (file_key).
CREATE TABLE site_publications (
    id                    INTEGER PRIMARY KEY AUTOINCREMENT,
    kind                  TEXT NOT NULL CHECK (kind IN ('level', 'enemy')),
    target_id             TEXT NOT NULL,
    base_version          INTEGER NOT NULL CHECK (base_version >= 0),
    records               TEXT NOT NULL CHECK (records IN ('keep', 'reset')),
    file_key              TEXT NOT NULL,
    file_sha256           TEXT NOT NULL,
    file_size             INTEGER NOT NULL,
    -- La version du jeu qui connaît tous les types et propriétés du fichier (server/src/objectTypes.json, « since ») :
    -- un jeu plus ancien ne la publie pas (et la révision publiée ne va qu'aux jeux d'au moins la version du sien).
    min_game_version      TEXT,
    -- pending : en attente du jeu ; working : un jeu le prépare (claimed_at) ; done / failed / cancelled : fini.
    status                TEXT NOT NULL DEFAULT 'pending' CHECK (status IN ('pending', 'working', 'done', 'failed', 'cancelled')),
    result_version        INTEGER,
    error                 TEXT,
    requested_by          TEXT NOT NULL REFERENCES players (id) ON DELETE CASCADE,
    requested_by_username TEXT NOT NULL,
    created_at            TEXT NOT NULL,
    claimed_at            TEXT,
    finished_at           TEXT
);
CREATE INDEX site_publications_by_requester ON site_publications (requested_by, status);
CREATE INDEX site_publications_recent ON site_publications (created_at);
