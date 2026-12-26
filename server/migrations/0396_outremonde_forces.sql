-- 2.220: how much stronger L'Outremonde's creatures are by their distance from the Seuil, by band of 20 rooms (band 0:
-- 0 to 19 rooms away … band 4: 80 and more), as an administrator sets it (Admin › Config › Force selon la distance)
-- instead of the world's (+25 % a band). A row removed: the world's percent again. The games read them
-- (GET /outremonde/forces) and keep them for offline play.
CREATE TABLE outremonde_forces (
    band                INTEGER PRIMARY KEY CHECK (band BETWEEN 0 AND 4),
    percent             INTEGER NOT NULL CHECK (percent BETWEEN 0 AND 300),
    updated_by          TEXT NOT NULL,
    updated_by_username TEXT NOT NULL,
    updated_at          TEXT NOT NULL
);
