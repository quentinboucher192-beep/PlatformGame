-- 2.152 Atelier Claude (aiDraw.ts): a texture being drawn, held by one session of the site (one computer), so that two
-- computers do not redraw it at once. A lock lapses 3 minutes after its last renewal (each answer of Claude, and the
-- atelier's renewal every minute while the drawings are not proposed). `session` is the session's token hash.
CREATE TABLE ai_locks (
    path TEXT PRIMARY KEY,
    session TEXT NOT NULL,
    player_id TEXT NOT NULL,
    since TEXT NOT NULL,
    expires_at TEXT NOT NULL
);
