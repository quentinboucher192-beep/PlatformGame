// 2.219: the preview of the rooms being changed, for Admin › Config › Commentaires des salles. From the catalogue of the
// wiki as the working tree's world makes it (src/wikiOutremonde.generated.json, written by scripts/site-i18n.mjs), it
// keeps the regions of the rooms named, in the form the wiki's map reads (index, then each region's rooms and map). The
// developer uploads it to R2 `outremonde/apercu.json` (wrangler r2 object put); the site shows it until that version is
// online. Only the regions kept stay « open » in its index: the map does not ask for the others.
//     node scripts/outremonde-apercu.mjs <out.json> <room> [<room>…]
import fs from "node:fs";

const [out, ...rooms] = process.argv.slice(2);
if (!out || rooms.length === 0) throw new Error("usage: node scripts/outremonde-apercu.mjs <out.json> <room> [<room>…]");
const wiki = JSON.parse(fs.readFileSync(new URL("../src/wikiOutremonde.generated.json", import.meta.url), "utf8"));
const maps = JSON.parse(fs.readFileSync(new URL("../src/wikiOutremondeCartes.generated.json", import.meta.url), "utf8"));
const regions = {};
for (const id of rooms) {
    const region = Object.keys(wiki.regions).find((r) => wiki.regions[r].rooms.some((x) => x.id === id));
    if (!region) throw new Error(`room ${id}: in no region of the world`);
    regions[region] ??= { rooms: wiki.regions[region].rooms, map: maps[region] };
}
const index = { ...wiki.index, regions: wiki.index.regions.map((g) => ({ ...g, open: !!g.open && g.id in regions })) };
fs.writeFileSync(out, JSON.stringify({ version: wiki.index.game_version, rooms, index, regions }));
console.log(`${out}: version ${wiki.index.game_version}, ${rooms.length} rooms in ${Object.keys(regions).join(", ")}, ${fs.statSync(out).size} bytes`);
