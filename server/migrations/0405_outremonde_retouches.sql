-- 2.228: the rooms of L'Outremonde an administrator touched up in the game's level editor (pause › Carte › Mode admin ›
-- Éditer cette salle). The touch-up itself (the room's objects and events) is in R2 `outremonde/retouches/<id>.json`;
-- this table says which, by whom, when. The site lists them (Admin › Config › Retouches des salles); the generator puts
-- the newest of each room back in the world (tools/levelgen/outremonde.py, data/outremonde/retouches/).
CREATE TABLE outremonde_retouches (
    id                  INTEGER PRIMARY KEY AUTOINCREMENT,
    room_id             TEXT NOT NULL,
    game_version        TEXT NOT NULL,
    objects             INTEGER NOT NULL,
    events              INTEGER NOT NULL,
    created_by          TEXT NOT NULL,
    created_by_username TEXT NOT NULL,
    created_at          TEXT NOT NULL
);
CREATE INDEX outremonde_retouches_created ON outremonde_retouches (created_at DESC);
