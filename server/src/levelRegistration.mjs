// The registration of the levels of a game release (the entries of `CosmicPlatformer
// --online-manifest`) as SQL statements: written into a D1 migration by
// scripts/levels-migration.mjs (no administration secret), run by POST /admin/levels
// (src/admin.ts, scripts/register-levels.mjs) and by the server tests. Pure: no file, no network.
// docs/online/CAMPAIGN_REVISIONS.md § 6.
//
// A revision of a level is its CONTENT HASH (the ranked fingerprint, which holds the file's own
// revision number, metadata.revision), never its number. For the content H of a level whose file
// says revision R:
//   1. H gets its row once (an existing revision is never modified), numbered R when R is above
//      every revision of the level on the server, else the next free number: an administrator's
//      online revisions may have taken R. (2.112: R was taken on staging, the release's row was
//      silently skipped, and every game played a content the server did not know.)
//   2. H becomes current when its row is above the current revision (a content new to the server
//      always is), or when the current revision was fingerprinted by a game older than the
//      release's generation of fingerprints (`ranking_since`, kRankingGenerationSince): no game
//      of this generation can play or rank it. Otherwise (an administrator published on top of
//      it since, with a game of this generation) the current revision stays.
//   3. Once H is current, every other active revision becomes legacy (their boards stay
//      readable, never mixed) and H is active.
//   4. The race layout of an EXTRÊME level and the records kept (data/levels/kept_records.json)
//      follow H.
// Every statement is guarded: applying them again changes nothing.

export class LevelRegistrationError extends Error {}

const fail = (message) => {
    throw new LevelRegistrationError(message);
};
const q = (s) => "'" + String(s).replace(/'/g, "''") + "'";
const n = (x) => (typeof x === "number" && Number.isFinite(x) ? String(x) : fail("nombre invalide"));
const int = (x) => (Number.isInteger(x) && x >= 1 && x <= 1_000_000 ? String(x) : fail("numéro de révision invalide"));
const hash = (h) => (typeof h === "string" && /^[0-9a-f]{64}$/.test(h) ? q(h) : fail("empreinte invalide"));
const id = (s) => (typeof s === "string" && /^[a-z0-9_]{1,64}$/.test(s) ? q(s) : fail("identifiant invalide : " + s));
export const SEMVER = /^\d{1,3}\.\d{1,3}\.\d{1,4}$/;
const semver = (v) => (typeof v === "string" && SEMVER.test(v) ? v : fail("version du jeu invalide : " + v));

/** A version of the game as a number that orders them (a·10⁸ + b·10⁴ + c). */
export function versionKey(v) {
    const [a, b, c] = semver(v).split(".").map(Number);
    return a * 100_000_000 + b * 10_000 + c;
}

/** The same number, computed by SQLite from a column holding 'a.b.c'. */
export function versionKeySql(col) {
    const rest = `substr(${col}, instr(${col}, '.') + 1)`;
    return `(CAST(${col} AS INTEGER) * 100000000 + CAST(${rest} AS INTEGER) * 10000 + CAST(substr(${rest}, instr(${rest}, '.') + 1) AS INTEGER))`;
}

/**
 * The statements (one line each, no comment) that register one entry `l` of the manifest.
 * `gameVersion`: the game that computed its hash (min_game_version of a new row);
 * `rankingSince`: the first game of its generation of fingerprints (null: rule 2b off);
 * `kept`: the hashes whose records stay valid on it (kept_records.json); `now`: ISO date.
 */
export function levelRegistrationSql(l, { gameVersion, rankingSince = null, kept = [], now }) {
    if (l === null || typeof l !== "object") fail("niveau invalide");
    const L = id(l.id);
    const H = hash(l.content_hash);
    const R = int(l.version);
    const G = q(semver(gameVersion));
    const known = `EXISTS (SELECT 1 FROM level_versions WHERE level_id = ${L} AND content_hash = ${H})`;
    const number = `(SELECT version FROM level_versions WHERE level_id = ${L} AND content_hash = ${H})`;
    const isCurrent = `EXISTS (SELECT 1 FROM levels WHERE id = ${L} AND content_hash = ${H})`;
    if (!Array.isArray(l.bounds) || !Array.isArray(l.spawn) || !Array.isArray(l.exit)) fail("dimensions, départ et sortie du niveau attendus");
    const out = [
        `INSERT INTO levels (id, name, planet_id, planet_name, level_order, current_version, content_hash, ranking_enabled) VALUES (${L}, ${q(l.name)}, ${id(l.planet_id)}, ${q(l.planet_name ?? "")}, ${n(l.order)}, ${R}, ${H}, 1) ON CONFLICT (id) DO UPDATE SET name = excluded.name, planet_id = excluded.planet_id, planet_name = excluded.planet_name, level_order = excluded.level_order;`,
        // 1. Its row, once: the file's number when free and above every revision, else the next one.
        `INSERT INTO level_versions (level_id, version, content_hash, compatibility_status, min_game_version, total_collectibles, total_enemies, time_limit_ms, min_time_ms, bounds_w, bounds_h, spawn_x, spawn_y, exit_x, exit_y, exit_w, exit_h, created_at) SELECT ${L}, MAX(${R}, COALESCE((SELECT MAX(version) FROM level_versions WHERE level_id = ${L}), 0) + 1), ${H}, 'active', ${G}, ${n(l.total_collectibles)}, ${n(l.total_enemies)}, ${n(l.time_limit_ms)}, ${n(l.min_time_ms)}, ${n(l.bounds[0])}, ${n(l.bounds[1])}, ${n(l.spawn[0])}, ${n(l.spawn[1])}, ${n(l.exit[0])}, ${n(l.exit[1])}, ${n(l.exit[2])}, ${n(l.exit[3])}, ${q(now)} WHERE NOT ${known};`,
    ];
    // 2. Current: above the current revision, or the current one is of an older generation.
    const older = rankingSince
        ? ` OR EXISTS (SELECT 1 FROM level_versions c WHERE c.level_id = ${L} AND c.content_hash = levels.content_hash AND ${versionKeySql("c.min_game_version")} < ${versionKey(rankingSince)})`
        : "";
    out.push(
        `UPDATE levels SET current_version = ${number}, content_hash = ${H} WHERE id = ${L} AND content_hash <> ${H} AND EXISTS (SELECT 1 FROM level_versions WHERE level_id = ${L} AND content_hash = ${H} AND compatibility_status <> 'disabled') AND (current_version < ${number}${older});`,
    );
    // 3. The others legacy, H active.
    out.push(`UPDATE level_versions SET compatibility_status = 'legacy' WHERE level_id = ${L} AND content_hash <> ${H} AND compatibility_status = 'active' AND ${isCurrent};`);
    out.push(`UPDATE level_versions SET compatibility_status = 'active' WHERE level_id = ${L} AND content_hash = ${H} AND compatibility_status = 'legacy' AND ${isCurrent};`);
    // 4. Records kept from earlier versions (no major change, 2.50): their boards are linked and
    // the players' best times carried over (as « Garder les records » does for an administrator).
    for (const k of kept) {
        if (typeof k !== "string" || k === l.content_hash) continue;
        const K = hash(k);
        out.push(
            `INSERT OR IGNORE INTO campaign_board_links (level_id, to_hash, from_hash, created_at) SELECT ${L}, ${H}, ${K}, ${q(now)} WHERE ${known};`,
        );
        out.push(
            `INSERT OR IGNORE INTO campaign_board_links (level_id, to_hash, from_hash, created_at) SELECT ${L}, ${H}, from_hash, ${q(now)} FROM campaign_board_links WHERE level_id = ${L} AND to_hash = ${K} AND from_hash <> ${H} AND ${known};`,
        );
        out.push(
            `INSERT INTO player_bests (player_id, level_id, level_hash, category, record_id, time_ms, achieved_at) SELECT player_id, level_id, ${H}, category, record_id, time_ms, achieved_at FROM player_bests WHERE level_hash = ${K} AND ${known} ON CONFLICT (player_id, level_hash, category) DO UPDATE SET record_id = excluded.record_id, time_ms = excluded.time_ms, achieved_at = excluded.achieved_at WHERE excluded.time_ms < player_bests.time_ms;`,
        );
    }
    // EXTRÊME level: the layout of its race (« course à la vérification »).
    if (l.race) out.push(`UPDATE level_versions SET race = ${q(JSON.stringify(l.race))} WHERE level_id = ${L} AND content_hash = ${H};`);
    return out;
}

/** The generation fields of a manifest: { gameVersion, rankingSince } (rankingSince null when absent). */
export function manifestVersions(manifest) {
    if (manifest === null || typeof manifest !== "object" || manifest.format !== "cosmic.online_manifest" || !Array.isArray(manifest.levels))
        fail("manifeste invalide");
    const gameVersion = semver(manifest.game_version);
    const rankingSince = manifest.ranking_since === undefined || manifest.ranking_since === null ? null : semver(manifest.ranking_since);
    return { gameVersion, rankingSince };
}
