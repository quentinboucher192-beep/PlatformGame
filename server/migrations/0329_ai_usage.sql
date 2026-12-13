-- Atelier Claude (site de gestion, docs/online/SITE.md « Atelier Claude », src/aiDraw.ts): each call made to the
-- Claude API with the Worker's key (secret ANTHROPIC_API_KEY), its tokens and its estimated cost in dollars. The
-- daily ceiling (AI_DAILY_BUDGET_USD) is the sum of a UTC day; nothing of the conversation itself is kept.
CREATE TABLE IF NOT EXISTS ai_usage (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    day TEXT NOT NULL,
    created_at TEXT NOT NULL,
    player_id TEXT NOT NULL,
    path TEXT NOT NULL,
    model TEXT NOT NULL,
    input_tokens INTEGER NOT NULL DEFAULT 0,
    output_tokens INTEGER NOT NULL DEFAULT 0,
    cache_read_tokens INTEGER NOT NULL DEFAULT 0,
    cache_write_tokens INTEGER NOT NULL DEFAULT 0,
    cost_usd REAL NOT NULL DEFAULT 0,
    stop_reason TEXT
);
CREATE INDEX IF NOT EXISTS ai_usage_day ON ai_usage (day);
