-- 2.222: each ordinary creature of L'Outremonde by its distance from the Seuil, by band of 20 rooms (0: 0 to 19 rooms
-- away … 4: 80 and more), as an administrator sets it (Admin › Config › Créatures selon la distance): its health and
-- blows added in % (NULL: the band's, outremonde_forces, else the world's) and the attacks it may use (a JSON list of
-- its attack ids; NULL: those its definition opens at that band). A row removed: the world's again. The games read
-- them (GET /outremonde/creatures) and keep them for offline play.
CREATE TABLE outremonde_creatures (
    enemy               TEXT NOT NULL,
    band                INTEGER NOT NULL CHECK (band BETWEEN 0 AND 4),
    pv                  INTEGER CHECK (pv IS NULL OR pv BETWEEN 0 AND 300),
    coups               INTEGER CHECK (coups IS NULL OR coups BETWEEN 0 AND 300),
    attaques            TEXT,
    updated_by          TEXT NOT NULL,
    updated_by_username TEXT NOT NULL,
    updated_at          TEXT NOT NULL,
    PRIMARY KEY (enemy, band)
);
