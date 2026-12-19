-- Site communautaire (web.ts, forum.ts, docs/online/SITE.md « Site communautaire ») : n'importe quel joueur s'y
-- connecte avec son compte du jeu (pseudo + mot de passe, ou un lien à usage unique ouvert depuis le jeu). La session
-- du site est un cookie HttpOnly dont seul le SHA-256 est gardé ; elle n'ouvre qu'une liste fermée de routes.
CREATE TABLE web_sessions (
    token_hash   TEXT PRIMARY KEY,
    player_id    TEXT NOT NULL REFERENCES players (id) ON DELETE CASCADE,
    created_at   TEXT NOT NULL,
    expires_at   TEXT NOT NULL,
    last_used_at TEXT NOT NULL,
    client_info  TEXT
);
CREATE INDEX web_sessions_player ON web_sessions (player_id);
CREATE INDEX web_sessions_expires ON web_sessions (expires_at);

-- « Ouvrir mon compte sur le site » (le jeu) : 5 minutes, une seule fois.
CREATE TABLE web_login_links (
    token_hash TEXT PRIMARY KEY,
    player_id  TEXT NOT NULL REFERENCES players (id) ON DELETE CASCADE,
    created_at TEXT NOT NULL,
    expires_at TEXT NOT NULL,
    used_at    TEXT
);
CREATE INDEX web_login_links_player ON web_login_links (player_id);

-- La file « À jouer » : un niveau en ligne envoyé depuis le site ; le jeu du même compte le télécharge tout seul
-- (delivered_at) et le range dans « Envoyés depuis le site ».
CREATE TABLE web_queue (
    player_id    TEXT NOT NULL REFERENCES players (id) ON DELETE CASCADE,
    level_id     TEXT NOT NULL REFERENCES community_levels (id) ON DELETE CASCADE,
    created_at   TEXT NOT NULL,
    delivered_at TEXT,
    PRIMARY KEY (player_id, level_id)
);
CREATE INDEX web_queue_pending ON web_queue (player_id, delivered_at);

-- Le forum : des sujets par catégorie ; leurs messages passent par le moteur de commentaires (workshop.ts,
-- FORUM_STORE) : réponses, réactions, signalements, modération comme partout.
CREATE TABLE forum_topics (
    id           TEXT PRIMARY KEY,
    category     TEXT NOT NULL,
    author_id    TEXT NOT NULL REFERENCES players (id) ON DELETE CASCADE,
    title        TEXT NOT NULL,
    created_at   TEXT NOT NULL,
    last_post_at TEXT NOT NULL,
    status       TEXT NOT NULL DEFAULT 'open' CHECK (status IN ('open', 'removed'))
);
CREATE INDEX forum_topics_category ON forum_topics (category, status, last_post_at);

CREATE TABLE forum_posts (
    id            TEXT PRIMARY KEY,
    thread        TEXT NOT NULL,             -- 'topic:<forum_topics.id>'
    author_id     TEXT NOT NULL REFERENCES players (id) ON DELETE CASCADE,
    parent_id     TEXT REFERENCES forum_posts (id) ON DELETE CASCADE,
    body          TEXT NOT NULL,
    body_hash     TEXT NOT NULL,
    created_at    TEXT NOT NULL,
    edited_at     TEXT,
    deleted_at    TEXT,
    pinned_at     TEXT,
    hidden        INTEGER NOT NULL DEFAULT 0,
    report_count  INTEGER NOT NULL DEFAULT 0,
    reply_count   INTEGER NOT NULL DEFAULT 0,
    r_like        INTEGER NOT NULL DEFAULT 0,
    r_love        INTEGER NOT NULL DEFAULT 0,
    r_funny       INTEGER NOT NULL DEFAULT 0,
    r_impressive  INTEGER NOT NULL DEFAULT 0,
    r_not_useful  INTEGER NOT NULL DEFAULT 0
);
CREATE INDEX forum_posts_thread ON forum_posts (thread, parent_id, created_at);
CREATE INDEX forum_posts_author ON forum_posts (author_id, created_at);
CREATE INDEX forum_posts_parent ON forum_posts (parent_id);

CREATE TABLE forum_post_reactions (
    comment_id TEXT NOT NULL REFERENCES forum_posts (id) ON DELETE CASCADE,
    player_id  TEXT NOT NULL REFERENCES players (id) ON DELETE CASCADE,
    kind       TEXT NOT NULL CHECK (kind IN ('like', 'love', 'funny', 'impressive', 'not_useful')),
    created_at TEXT NOT NULL,
    PRIMARY KEY (comment_id, player_id)
);
CREATE INDEX forum_post_reactions_player ON forum_post_reactions (player_id);

CREATE TABLE forum_post_reports (
    comment_id  TEXT NOT NULL REFERENCES forum_posts (id) ON DELETE CASCADE,
    reporter_id TEXT NOT NULL REFERENCES players (id) ON DELETE CASCADE,
    reason      TEXT NOT NULL,
    created_at  TEXT NOT NULL,
    PRIMARY KEY (comment_id, reporter_id)
);
