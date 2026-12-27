// Writes src/enemyCatalog.json from the game's native enemies (data/enemies/*.json): the server
// only accepts a revision of an entity shipped with the game (ADMINISTRATION › Ennemis,
// docs/online/ENEMY_REVISIONS.md) and only shows names from this copy. 2.216: also src/bossCatalog.json, the whole
// definitions of the bosses and guardians (those with a « boss » block), that the site's Config opens when no
// revision is online (tests/test_object_types_export.cpp checks both copies against the game). 2.222: also
// src/creatureCatalog.json, L'Outremonde's ordinary creatures (an « outremonde » region, no « boss » block) and their
// attacks with the band each is open from (« outremondeDes », 0 by default): Config › Créatures selon la distance.
//     node scripts/enemies-catalog.mjs
import { readFileSync, readdirSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const root = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
const dir = join(root, "data", "enemies");
const enemies = [];
const bosses = [];
const creatures = [];
for (const f of readdirSync(dir).filter((f) => f.endsWith(".json")).sort()) {
    const d = JSON.parse(readFileSync(join(dir, f), "utf8"));
    if (d.format !== "cosmic.enemy" || typeof d.id !== "string" || !/^[a-z0-9_]{1,64}$/.test(d.id)) throw new Error(`${f} : entité invalide`);
    if (enemies.some((e) => e.id === d.id)) throw new Error(`${d.id} : identifiant en double`);
    enemies.push({ id: d.id, name: typeof d.name === "string" ? d.name : d.id });
    if (d.boss && typeof d.boss === "object") bosses.push(d);
    else if (typeof d.outremonde === "string")
        creatures.push({
            id: d.id,
            name: typeof d.name === "string" ? d.name : d.id,
            region: d.outremonde,
            attacks: (Array.isArray(d.attacks) ? d.attacks : []).map((a) => ({ id: a.id, name: a.name ?? a.id, des: a.outremondeDes ?? 0 })),
        });
}
writeFileSync(join(root, "server", "src", "enemyCatalog.json"), JSON.stringify({ enemies }, null, 1) + "\n");
writeFileSync(join(root, "server", "src", "bossCatalog.json"), JSON.stringify({ bosses }) + "\n");
writeFileSync(join(root, "server", "src", "creatureCatalog.json"), JSON.stringify({ creatures }, null, 1) + "\n");
console.log(`${enemies.length} entités natives écrites dans src/enemyCatalog.json, ${bosses.length} boss dans src/bossCatalog.json, ${creatures.length} créatures dans src/creatureCatalog.json`);
