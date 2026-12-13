-- Site de gestion, étape 6 (2.151, docs/ASSET_OVERRIDES.md « Haute résolution », docs/online/SITE.md): a texture replaced
-- by a PNG 2 or 4 times larger than the original (smooth art drawn by the game at the screen's resolution).
--
-- `scale` is the revision's resolution over the original of its path: its PNG is exactly width·scale × height·scale
-- of that original (the same frame grid, anchors and ground line in logical pixels, multiplied by `scale`); `width`
-- and `height` stay the PNG's real size. 1 for every revision imported before 2.151. The server accepts ×2 or ×4 only
-- when both sides stay ≤ 8192 px and the pixels ≤ 16 777 216 (assetOverrides.ts, pngCheck.ts allowedScales).
--
-- Display only: the simulation never reads a replaced file, so nothing else changes (assetsGeneration included). The
-- games before 2.151 never receive a revision whose scale is not 1 (GET /assets/overrides without `scales`): they keep
-- the original of that path. Part of the server's backups like the rest of the table.

ALTER TABLE asset_overrides ADD COLUMN scale INTEGER NOT NULL DEFAULT 1 CHECK (scale IN (1, 2, 4));
