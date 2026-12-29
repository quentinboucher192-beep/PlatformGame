-- 2.235: the settings of Nova's forms in L'Outremonde (Mini, Foreuse, Boule, Géante, Poisson, Ressort, Ombre, Hélico),
-- as an administrator sets them (Admin › Config › Formes de Nova) instead of their value of origin: one row a setting
-- changed (« mini.largeur »…, src/outremondeFormes.ts). A row removed: its origin again. The games read them
-- (GET /outremonde/formes), write them into the next visit built and keep them for offline play.
CREATE TABLE outremonde_formes (
    id                  TEXT PRIMARY KEY,
    value               REAL NOT NULL,
    updated_by          TEXT NOT NULL,
    updated_by_username TEXT NOT NULL,
    updated_at          TEXT NOT NULL
);
