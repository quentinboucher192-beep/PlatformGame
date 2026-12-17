// Writes src/challengeCatalog.json from the game's files, for the daily challenges: per
// campaign level (data/planets/*.json lists them, data/levels/<id>.json describes them) its
// revision (metadata.revision, the number the server registers), power slots, start powers,
// every power the level offers or asks for, and the times of its gold and platinum medals
// (the Silver and Gold tiers of an automatic challenge), its place in its planet (2.33: the
// weeks draw the 3rd / 4th / last level of a planet, the months the last one: the « Épreuves »
// and the final level); per power (data/powers) its input; the player's maximum health
// (data/player.json). The server draws the automatic challenges from this copy and never
// from client data. 2.166 (liveEvents.ts): each planet's name, and per level the bosses fought
// there (an `enemy` object whose data/enemies file has a `boss` block), for the eclipses and
// the wandering bosses of the events.
//     node scripts/challenge-catalog.mjs [manifest.json]
// With the manifest of the release (`CosmicPlatformer --online-manifest manifest.json`, the one
// of scripts/levels-migration.mjs), each level also gets its ranked fingerprint
// (`content_hash`): the server then recognises its revision by it, even when it registered it
// under another number than the file's (an administrator's online revision took that number).
import { readdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const root = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (...p) => JSON.parse(readFileSync(join(root, ...p), "utf8"));
const MAX_SLOTS = 8; // LevelData::kMaxPowerSlots
const DEFAULT_SLOTS = 4; // LevelData::kDefaultMaxPowers

const powers = {};
for (const f of readdirSync(join(root, "data", "powers")).sort()) {
    if (!f.endsWith(".json")) continue;
    const p = read("data", "powers", f);
    if (p.format !== "cosmic.power" || typeof p.id !== "string" || !/^[a-z0-9_]{1,64}$/.test(p.id)) continue;
    powers[p.id] = typeof p.input === "string" ? p.input : "";
}

const bossIds = new Set();
for (const f of readdirSync(join(root, "data", "enemies")).sort()) {
    if (!f.endsWith(".json")) continue;
    const e = read("data", "enemies", f);
    if (e.format === "cosmic.enemy" && typeof e.id === "string" && e.boss) bossIds.add(e.id);
}

const campaign = [];
const planets = {};
for (const f of readdirSync(join(root, "data", "planets")).sort()) {
    if (!f.endsWith(".json")) continue;
    const planet = read("data", "planets", f);
    planets[planet.id] = typeof planet.name === "string" ? planet.name : planet.id;
    const list = planet.levels ?? [];
    list.forEach((id, i) => campaign.push({ id, planet: planet.id, order: i + 1, last: i === list.length - 1 }));
}

const levels = {};
for (const { id, planet, order, last } of campaign.sort((a, b) => (a.id < b.id ? -1 : a.id > b.id ? 1 : 0))) {
    const l = read("data", "levels", `${id}.json`);
    if (l.format !== "cosmic.level" || l.id !== id) throw new Error(`${id} : fichier de niveau inattendu`);
    const start = (l.startPowers ?? []).filter((p) => typeof p === "string" && p in powers);
    const offered = new Set(start);
    for (const o of l.objects ?? []) {
        const p = o?.props?.power;
        if ((o.type === "power_unlock" || o.type === "power_gate") && typeof p === "string" && p in powers) offered.add(p);
    }
    // As LevelData::powerSlots(): never fewer than the start powers; 0 = no limit.
    const maxPowers = Number.isInteger(l.maxPowers) ? l.maxPowers : DEFAULT_SLOTS;
    const slots = maxPowers <= 0 ? MAX_SLOTS : Math.min(MAX_SLOTS, Math.max(maxPowers, start.length));
    const gold = l.medals?.gold?.maxTime;
    const platinum = l.medals?.platinum?.maxTime;
    if (!(gold > 0) || !(platinum > 0)) throw new Error(`${id} : médailles d'or et de platine attendues`);
    const timerMode = l.timer?.mode ?? "unlimited";
    const bosses = new Set((l.objects ?? []).filter((o) => o?.type === "enemy" && bossIds.has(o.props?.enemy)).map((o) => o.props.enemy));
    levels[id] = {
        name: l.name,
        planet,
        // Place in the planet (1 = first level) and whether it is the planet's last one
        // (among the levels drawn automatically: an EXTRÊME level added after the planet's
        // final level, such as noyau_03 in 2.34, leaves that final level the last one).
        order,
        last,
        revision: Math.max(1, l.metadata?.revision | 0 || 1),
        slots,
        start_powers: start,
        level_powers: [...offered].sort(),
        silver_ms: Math.round(gold * 1000),
        gold_ms: Math.round(platinum * 1000),
        // EXTRÊME levels and levels with counted lives are never drawn automatically: their
        // rules already decide how many times the player may fall.
        auto: l.extreme !== true && timerMode !== "challenge" && !((l.lives | 0) > 0),
        bosses: [...bosses].sort(),
    };
}

for (const l of Object.values(levels)) {
    const later = Object.values(levels).some((o) => o.planet === l.planet && o.auto && o.order > l.order);
    l.last = l.auto && !later;
}

// The fingerprints of the release (optional): the manifest must be of these very files.
if (process.argv[2]) {
    const manifest = JSON.parse(readFileSync(process.argv[2], "utf8"));
    if (manifest.format !== "cosmic.online_manifest" || !Array.isArray(manifest.levels)) throw new Error("manifeste invalide");
    for (const [id, l] of Object.entries(levels)) {
        const m = manifest.levels.find((x) => x?.id === id);
        if (!m) throw new Error(`${id} : absent du manifeste`);
        if (m.version !== l.revision) throw new Error(`${id} : révision ${m.version} dans le manifeste, ${l.revision} dans data/levels`);
        if (typeof m.content_hash !== "string" || !/^[0-9a-f]{64}$/.test(m.content_hash)) throw new Error(`${id} : empreinte invalide`);
        l.content_hash = m.content_hash;
    }
} else console.error("Sans manifeste : le serveur reconnaîtra les révisions à leur numéro seulement.");

const player = read("data", "player.json");
const out = { version: 2, player_max_hearts: Math.max(1, Math.min(20, player.maxHealth | 0)), powers, planets, levels };
writeFileSync(join(root, "server", "src", "challengeCatalog.json"), JSON.stringify(out, null, 1) + "\n");
const auto = Object.values(levels).filter((l) => l.auto).length;
console.log(`${Object.keys(levels).length} niveaux (${auto} tirables), ${Object.keys(powers).length} pouvoirs`);
