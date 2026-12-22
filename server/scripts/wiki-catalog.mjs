// 2.178: the community site's wiki, read from the game's own data (data/planets, levels, enemies, powers, achievements),
// in French with the English of data/i18n/en.json. Written to src/wikiCatalog.generated.json (git-ignored) by
// site-i18n.mjs, so that every deploy carries the content of the version it ships; the Worker adds the live figures
// (web.ts wiki).
import fs from "node:fs";
import path from "node:path";

const PLANETS = ["sylvanox", "pyralis", "glacior", "noyau", "confins", "drakonys", "aethra"];

export function wikiCatalog(dataDir, strings) {
    const read = (...p) => JSON.parse(fs.readFileSync(path.join(dataDir, ...p), "utf8"));
    const en = (fr) => (typeof fr === "string" && strings[fr]) || fr || "";
    const named = (o) => ({ name: o.name ?? o.id, name_en: en(o.name ?? o.id), description: o.description ?? "", description_en: en(o.description ?? "") });

    const enemies = {};
    for (const f of fs.readdirSync(path.join(dataDir, "enemies")).filter((f) => f.endsWith(".json")).sort()) {
        const e = read("enemies", f);
        if (e.outremonde) continue; // a native of L'Outremonde: the wiki never gives the hidden world away
        enemies[e.id] = {
            id: e.id,
            ...named(e),
            family: e.family ?? "ground",
            hp: e.hp ?? 2,
            damage: e.contactDamage ?? 1,
            speed: e.speed ?? 40,
            flying: !!e.flying,
            boss: !!(e.boss ?? e.isBoss),
            attacks: (e.attacks ?? []).map((a) => ({ name: a.name ?? a.id ?? "", name_en: en(a.name ?? a.id ?? ""), damage: a.damage ?? 1 })),
            levels: [],
            placed: 0,
        };
    }
    const powers = {};
    for (const f of fs.readdirSync(path.join(dataDir, "powers")).filter((f) => f.endsWith(".json")).sort()) {
        const p = read("powers", f);
        powers[p.id] = { id: p.id, ...named(p), energy: p.energyCost ?? 0, cooldown: p.cooldown ?? 0, levels: [] };
    }

    const planets = [];
    const levels = [];
    const mechanics = {};
    for (const pid of PLANETS) {
        const p = read("planets", pid + ".json");
        planets.push({ id: p.id, ...named(p), subtitle: p.subtitle ?? "", subtitle_en: en(p.subtitle ?? ""), type: p.type, difficulty: p.difficulty, relics: p.relics ?? 0, levels: p.levels });
        p.levels.forEach((lid, i) => {
            const l = read("levels", lid + ".json");
            const count = {};
            for (const o of l.objects ?? []) count[o.type] = (count[o.type] ?? 0) + 1;
            const foes = new Map();
            const bosses = new Set();
            for (const o of l.objects ?? []) {
                if (o.type !== "enemy") continue;
                const id = o.props?.enemy;
                if (!enemies[id]) continue;
                foes.set(id, (foes.get(id) ?? 0) + 1);
                if (o.props?.boss || enemies[id].boss) bosses.add(id);
            }
            for (const [id, n] of foes) {
                enemies[id].levels.push(lid);
                enemies[id].placed += n;
            }
            const given = new Set([...(l.startPowers ?? []), ...(l.objects ?? []).filter((o) => o.type === "power_unlock").map((o) => o.props?.power)]);
            for (const id of given) if (powers[id]) powers[id].levels.push(lid);
            for (const [type, n] of Object.entries(count)) {
                const m = (mechanics[type] ??= { levels: [], placed: 0 });
                m.levels.push(lid);
                m.placed += n;
            }
            const medal = (k) => l.medals?.[k]?.maxTime ?? null;
            levels.push({
                id: lid,
                ...named(l),
                planet: pid,
                order: i + 1,
                difficulty: l.difficulty ?? 1,
                relics_needed: i === 0 ? (p.relics ?? 0) : (p.levelRelics?.[i] ?? p.relics ?? 0),
                relics: count.relic ?? 0,
                shards: count.shard ?? 0,
                checkpoints: count.checkpoint ?? 0,
                enemies: count.enemy ?? 0,
                bosses: [...bosses],
                powers: [...given].filter((id) => powers[id]),
                width: (l.bounds?.[2] ?? 0) - (l.bounds?.[0] ?? 0),
                height: (l.bounds?.[3] ?? 0) - (l.bounds?.[1] ?? 0),
                time_limit: l.timer?.mode === "limited" ? (l.timer.limit ?? null) : null,
                medals: { silver: medal("silver"), gold: medal("gold"), platinum: medal("platinum") },
                objects: Object.keys(count).length,
            });
        });
    }
    const ach = read("achievements", "achievements.json");
    const achievements = (ach.achievements ?? []).map((a) => ({ id: a.id, category: a.category, ...named(a), stars: a.stars ?? 1 }));
    const categories = (ach.categories ?? []).map((c) => (typeof c === "string" ? { id: c, name: c, name_en: en(c) } : { id: c.id, ...named(c) }));
    return {
        planets,
        levels,
        enemies: Object.values(enemies),
        powers: Object.values(powers),
        mechanics: Object.entries(mechanics).map(([type, m]) => ({ type, levels: m.levels.length, placed: m.placed })),
        achievements,
        achievement_categories: categories,
    };
}
