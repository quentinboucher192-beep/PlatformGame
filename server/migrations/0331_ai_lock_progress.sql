-- 2.152 Atelier Claude: how far the drawing of a held texture is (0 to 100, said by the session that holds it with
-- POST /site/ai/locks {progress}; NULL when not said), shown next to its ✎ in Assets.
ALTER TABLE ai_locks ADD COLUMN progress INTEGER;
