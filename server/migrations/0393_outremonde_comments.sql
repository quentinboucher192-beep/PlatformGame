-- 2.217: the comments an administrator writes on a room of L'Outremonde from the game's admin mode (pause › Mode
-- admin › Commenter cette salle). The site lists them (Admin › Config › Commentaires des salles) with how far each
-- one went, kept in R2 (outremonde/commentaires_suivi.json) by whoever handles them.
CREATE TABLE outremonde_comments (
    id                  INTEGER PRIMARY KEY AUTOINCREMENT,
    room_id             TEXT NOT NULL,
    text                TEXT NOT NULL CHECK (length(text) BETWEEN 1 AND 1000),
    game_version        TEXT NOT NULL,
    created_by          TEXT NOT NULL,
    created_by_username TEXT NOT NULL,
    created_at          TEXT NOT NULL
);
CREATE INDEX outremonde_comments_created ON outremonde_comments (created_at DESC);
