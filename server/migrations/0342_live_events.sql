-- 2.165 Événements (liveEvents.ts, docs/online/EVENTS.md): events scheduled from the site de gestion, read by the game
-- with GET /events. Dates in ISO UTC; an event stopped early keeps its ends_at and gets stopped_at.
CREATE TABLE live_events (
    id                TEXT PRIMARY KEY,
    kind              TEXT NOT NULL CHECK (kind IN ('star_shower', 'bonus_weekend', 'festival')),
    title_fr          TEXT NOT NULL,
    title_en          TEXT NOT NULL DEFAULT '',
    body_fr           TEXT NOT NULL DEFAULT '',
    body_en           TEXT NOT NULL DEFAULT '',
    starts_at         TEXT NOT NULL,
    ends_at           TEXT NOT NULL,
    lumen_multiplier  INTEGER NOT NULL DEFAULT 1 CHECK (lumen_multiplier BETWEEN 1 AND 3),
    reward_multiplier INTEGER NOT NULL DEFAULT 1 CHECK (reward_multiplier BETWEEN 1 AND 3),
    ambiance          TEXT NOT NULL DEFAULT '' CHECK (ambiance IN ('', 'shooting_stars', 'snow', 'shadows', 'fireworks')),
    reward_cosmetic   TEXT,
    stopped_at        TEXT,
    created_by        TEXT REFERENCES players (id) ON DELETE SET NULL,
    created_at        TEXT NOT NULL,
    updated_at        TEXT NOT NULL
);
CREATE INDEX live_events_ends ON live_events (ends_at);
