// Writes the English dictionaries of the site de gestion from the game's dictionary (data/i18n/en.json):
//   server/site/i18n.en.json   the site's own texts (t("…"), N_("…"), data-t), French → English
//   server/site/names.en.json  the game's short names, for the folders and users the asset manifest gives in French
//   server/src/siteFiles.generated.ts   every file of server/site/, served by the Worker under /site/
// All are generated (git-ignored): Wrangler runs this script before every `wrangler deploy` and `wrangler dev`
// (the "build" step of wrangler.jsonc), vitest.config.ts and `npm run typecheck` too, so the site always ships its
// current files with the English of the current dictionary.
// Usage (from server/): node scripts/site-i18n.mjs — exit 1 if a site text has no English: add it to
// data/i18n/en.json (python3 tools/i18n/extract.py lists it too; test/siteI18n.test.ts fails on it).
import fs from "node:fs";
import path from "node:path";
import { createHash } from "node:crypto";
import { namesDictionary, serialize, siteDictionary, siteStrings } from "./site-i18n-lib.mjs";
import { wikiCatalog } from "./wiki-catalog.mjs";
import { outremondeCatalog } from "./outremonde-catalog.mjs";
import { missingPictures } from "./outremonde-types.mjs";

const here = path.dirname(new URL(import.meta.url).pathname);
const siteDir = path.join(here, "../site");
const strings = JSON.parse(fs.readFileSync(path.join(here, "../../data/i18n/en.json"), "utf8")).strings ?? {};
const files = Object.fromEntries(
    fs
        .readdirSync(siteDir)
        .filter((f) => f.endsWith(".js") || f.endsWith(".html"))
        .sort()
        .map((f) => [f, fs.readFileSync(path.join(siteDir, f), "utf8")]),
);
const texts = siteStrings(files);
const { dict, missing, badSlots } = siteDictionary(texts, strings);
for (const k of missing) console.error("sans anglais :", JSON.stringify(k));
for (const k of badSlots) console.error("emplacements différents :", JSON.stringify(k), "→", JSON.stringify(strings[k]));
const outputs = { "i18n.en.json": serialize(dict), "names.en.json": serialize(namesDictionary(strings)) };
for (const [name, text] of Object.entries(outputs)) {
    const file = path.join(siteDir, name);
    if (!fs.existsSync(file) || fs.readFileSync(file, "utf8") !== text) fs.writeFileSync(file, text);
}
// 2.178: the community site's wiki, from the game's data of this version (web.ts wiki).
{
    const wiki = JSON.stringify(wikiCatalog(path.join(here, "../../data"), strings)) + "\n";
    const file = path.join(here, "../src/wikiCatalog.generated.json");
    if (!fs.existsSync(file) || fs.readFileSync(file, "utf8") !== wiki) fs.writeFileSync(file, wiki);
}
// The wiki of L'Outremonde, from the same data (outremonde-catalog.mjs): the game's version is the tree's own.
{
    const json = (f) => JSON.parse(fs.readFileSync(path.join(here, f), "utf8"));
    const version = /project\(CosmicPlatformer\s+VERSION\s+([0-9.]+)/.exec(fs.readFileSync(path.join(here, "../../CMakeLists.txt"), "utf8"))?.[1] ?? "";
    const { index, regions, maps, problems } = outremondeCatalog(path.join(here, "../../data"), strings, json("../src/outremondeRegistre.json"), json("../src/objectTypes.json"), json("../src/enemyFormat.json"), version);
    // The maps in a file of their own: one module of everything outgrew what the test pool sends its worker (2.235).
    const write = (name, value) => {
        const out = JSON.stringify(value) + "\n";
        const file = path.join(here, "../src", name);
        if (!fs.existsSync(file) || fs.readFileSync(file, "utf8") !== out) fs.writeFileSync(file, out);
    };
    write("wikiOutremonde.generated.json", { index, regions }); // whole, for scripts/outremonde-apercu.mjs
    write("wikiOutremondeCartes.generated.json", maps); // whole, for scripts/outremonde-apercu.mjs
    // What the Worker and its tests import: src/wikiOutremonde.generated.ts, over modules of at most about a MiB in
    // src/wikiOutremonde.parts/ (the index, a region each, each map's JSON text in pieces). The test pool sends every module
    // to its worker in one WebSocket message, which workerd refuses past a few MiB (2.243: 5.9 MiB, « 1009 Message is too large »).
    {
        const PIECE = 512 * 1024;
        const dir = path.join(here, "../src/wikiOutremonde.parts");
        fs.mkdirSync(dir, { recursive: true });
        const kept = new Set(), imports = [], regionEntries = [], carteEntries = [];
        const part = (name, value) => {
            write(`wikiOutremonde.parts/${name}`, value);
            kept.add(name);
            imports.push(`import p${imports.length} from "./wikiOutremonde.parts/${name}";`);
            return `p${imports.length - 1}`;
        };
        const indexName = part("index.json", index);
        for (const [id, region] of Object.entries(regions)) regionEntries.push(`        ${JSON.stringify(id)}: ${part(`region.${id}.json`, region)},`);
        for (const [id, map] of Object.entries(maps)) {
            const text = JSON.stringify(map), names = [];
            for (let at = 0; at < text.length; at += PIECE) names.push(part(`carte.${id}.${names.length}.json`, text.slice(at, at + PIECE))); // a JSON string: the piece of text itself
            carteEntries.push(`    ${JSON.stringify(id)}: [${names.join(", ")}],`);
        }
        for (const f of fs.readdirSync(dir)) if (!kept.has(f)) fs.unlinkSync(path.join(dir, f)); // a region or a piece gone
        const ts = `// Generated by scripts/site-i18n.mjs: L'Outremonde of the wiki (its index, its regions) and each region's map, its JSON text in pieces.
${imports.join("\n")}

export default {
    index: ${indexName},
    regions: {
${regionEntries.join("\n")}
    },
};

export const cartes: Record<string, string[]> = {
${carteEntries.join("\n")}
};
`;
        const file = path.join(here, "../src/wikiOutremonde.generated.ts");
        if (!fs.existsSync(file) || fs.readFileSync(file, "utf8") !== ts) fs.writeFileSync(file, ts);
    }
    for (const k of problems.missing_en) console.error("wiki de l'Outremonde, sans anglais :", JSON.stringify(k));
    for (const k of problems.unknown_types) console.error("wiki de l'Outremonde, type d'objet ni montré ni écarté (à ranger dans SHOWN_TYPES ou HIDDEN_TYPES de scripts/outremonde-types.mjs) :", k);
    for (const k of problems.homeless) console.error("wiki de l'Outremonde, objet hors de toute salle :", k);
    for (const k of problems.two_guardians) console.error("wiki de l'Outremonde, deux gardiens différents dans la salle :", k);
    for (const k of problems.forms) console.error("wiki de l'Outremonde, forme donnée par un gardien que le registre ne nomme pas :", k);
    if (problems.two_guardians.length || problems.forms.length) process.exit(1);
    // A picture the world asks for and the site lacks: nothing is delivered with a hole in its map or its pages.
    const pictures = missingPictures(index.art, await import("../site/outremonde-art.js"), await import("../site/outremonde-fiches-art.js"));
    if (pictures.length) {
        console.error("wiki de l'Outremonde, images manquantes (lancer python3 tools/site/outremonde_art.py, puis ce script) :", pictures.join(", "));
        process.exit(1);
    }
    if (!version || problems.missing_en.length || problems.unknown_types.length || problems.homeless.length) process.exit(1);
}
console.log(`${texts.length} textes du site, ${Object.keys(dict).length} traduits ; ${Object.keys(JSON.parse(outputs["names.en.json"])).length} noms du jeu.`);
if (missing.length || badSlots.length) process.exit(1);

// The site's files, carried by the Worker itself (src/siteFiles.generated.ts, git-ignored): every `wrangler deploy`
// takes the site with it, with no separate upload (Workers Static Assets needs its own upload token, which the
// delivery environment's proxy does not let through). src/index.ts serveSite answers /site/* from this table.
const TYPES = {
    ".html": "text/html; charset=utf-8",
    ".css": "text/css; charset=utf-8",
    ".js": "text/javascript; charset=utf-8",
    ".json": "application/json; charset=utf-8",
    ".svg": "image/svg+xml",
    ".txt": "text/plain; charset=utf-8",
};
const bodies = {};
for (const name of fs.readdirSync(siteDir).sort()) {
    if (!TYPES[path.extname(name)] || name === "version.json") {
        console.error("fichier du site d'un type inconnu ou réservé :", name);
        process.exit(1);
    }
    bodies[name] = fs.readFileSync(path.join(siteDir, name), "utf8");
}
// The site's version (all its files): written into index.html and version.json, so that an open page sees a new
// deploy by itself (app.js) and reloads, with no Ctrl+F5.
const VERSION_META = '<meta name="site-version" content="dev">';
if (!bodies["index.html"]?.includes(VERSION_META)) {
    console.error("index.html n'a plus", VERSION_META);
    process.exit(1);
}
const version = createHash("sha256").update(JSON.stringify(bodies)).digest("hex").slice(0, 16);
bodies["index.html"] = bodies["index.html"].replace(VERSION_META, `<meta name="site-version" content="${version}">`);
bodies["version.json"] = JSON.stringify({ version }) + "\n";
// Each body in pieces of 512 KiB (src/siteFiles.parts/, JSON strings), like the wiki's maps above: the test pool sends
// every module in one WebSocket message, and the whole site in one module neared the limit (1er janvier: 5.8 MiB).
const PIECE = 512 * 1024;
const partsDir = path.join(here, "../src/siteFiles.parts");
fs.mkdirSync(partsDir, { recursive: true });
const keptParts = new Set(), imports = [], entries = [];
for (const [name, body] of Object.entries(bodies)) {
    const pieces = [];
    for (let at = 0; at === 0 || at < body.length; at += PIECE) {
        const file = `${imports.length}.json`, text = JSON.stringify(body.slice(at, at + PIECE)) + "\n", where = path.join(partsDir, file);
        if (!fs.existsSync(where) || fs.readFileSync(where, "utf8") !== text) fs.writeFileSync(where, text);
        keptParts.add(file);
        imports.push(`import p${imports.length} from "./siteFiles.parts/${file}";`);
        pieces.push(`p${imports.length - 1}`);
    }
    const etag = `"${createHash("sha256").update(body).digest("hex").slice(0, 32)}"`;
    entries.push(`    ${JSON.stringify(name)}: { type: ${JSON.stringify(TYPES[path.extname(name)])}, etag: ${JSON.stringify(etag)}, body: [${pieces.join(", ")}].join("") },`);
}
for (const f of fs.readdirSync(partsDir)) if (!keptParts.has(f)) fs.unlinkSync(path.join(partsDir, f));
const generated =
    "// Generated by scripts/site-i18n.mjs from server/site/ (git-ignored): do not edit.\n" +
    imports.join("\n") +
    "\nexport const SITE_FILES: Record<string, { type: string; etag: string; body: string }> = {\n" +
    entries.join("\n") +
    "\n};\n";
const out = path.join(here, "../src/siteFiles.generated.ts");
if (!fs.existsSync(out) || fs.readFileSync(out, "utf8") !== generated) fs.writeFileSync(out, generated);
console.log(`${entries.length} fichiers du site dans src/siteFiles.generated.ts (${imports.length} morceaux).`);
