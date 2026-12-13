// Writes the English dictionaries of the site de gestion from the game's dictionary (data/i18n/en.json):
//   server/site/i18n.en.json   the site's own texts (t("…"), N_("…"), data-t), French → English
//   server/site/names.en.json  the game's short names, for the folders and users the asset manifest gives in French
// Both are generated (git-ignored): Wrangler runs this script before every `wrangler deploy` and `wrangler dev`
// (the "build" step of wrangler.jsonc), so the site always ships the English of the current dictionary.
// Usage (from server/): node scripts/site-i18n.mjs — exit 1 if a site text has no English: add it to
// data/i18n/en.json (python3 tools/i18n/extract.py lists it too; test/siteI18n.test.ts fails on it).
import fs from "node:fs";
import path from "node:path";
import { namesDictionary, serialize, siteDictionary, siteStrings } from "./site-i18n-lib.mjs";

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
console.log(`${texts.length} textes du site, ${Object.keys(dict).length} traduits ; ${Object.keys(JSON.parse(outputs["names.en.json"])).length} noms du jeu.`);
process.exit(missing.length || badSlots.length ? 1 : 0);
