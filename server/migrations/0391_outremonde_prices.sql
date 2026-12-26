-- 2.216: the shop prices of L'Outremonde an administrator sets (Admin › Config › Prix des boutiques), instead of the
-- world's (data/outremonde/objets.json). A row removed: the world's price again. The games read them
-- (GET /outremonde/prices) and keep them for offline play.
CREATE TABLE outremonde_prices (
    item_id             TEXT PRIMARY KEY,
    price               INTEGER NOT NULL CHECK (price BETWEEN 1 AND 99999),
    updated_by          TEXT NOT NULL,
    updated_by_username TEXT NOT NULL,
    updated_at          TEXT NOT NULL
);
