// The texts of the site de gestion (server/site/) and their English, shared by scripts/site-i18n.mjs (which
// writes the site's dictionaries) and test/siteI18n.test.ts (which fails when a text has no English).
// tools/i18n/extract.py reads the site with the same rules.
//
// A French text of the site is a literal given to t("…") or N_("…") in a .js file, or the text of an element
// marked data-t (or the value of data-t-aria-label, data-t-title, data-t-placeholder) in an .html file.

const JS_TEXT = /\b(?:t|N_)\(\s*(?:"((?:[^"\\\n]|\\.)*)"|'((?:[^'\\\n]|\\.)*)')/g;
const HTML_TEXT = /<[a-z][^>]*\sdata-t(?:\s[^>]*)?>([^<]+)</g;
const HTML_ATTR = /\sdata-t-(?:aria-label|title|placeholder)="([^"]+)"/g;

function unescapeJs(s) {
    return s.replace(/\\(u\{[0-9a-fA-F]+\}|u[0-9a-fA-F]{4}|x[0-9a-fA-F]{2}|.)/g, (_m, e) => {
        if (e[0] === "u") return String.fromCodePoint(parseInt(e.replace(/[u{}]/g, ""), 16));
        if (e[0] === "x") return String.fromCharCode(parseInt(e.slice(1), 16));
        return { n: "\n", t: "\t", r: "\r", 0: "\0" }[e] ?? e;
    });
}

const decodeHtml = (s) => s.replace(/&amp;/g, "&").replace(/&lt;/g, "<").replace(/&gt;/g, ">").replace(/&quot;/g, '"').replace(/&#39;/g, "'");

/** Every French text of the site's files ({name: content}), sorted. */
export function siteStrings(files) {
    const out = new Set();
    for (const [name, src] of Object.entries(files)) {
        if (name.endsWith(".js")) {
            // Comments out first (an apostrophe in a comment is not a literal).
            const code = src.replace(/\/\*[\s\S]*?\*\//g, "").replace(/(^|[^:\\])\/\/[^\n]*/g, "$1");
            for (const m of code.matchAll(JS_TEXT)) out.add(unescapeJs(m[1] ?? m[2] ?? ""));
        } else if (name.endsWith(".html")) {
            for (const m of src.matchAll(HTML_TEXT)) out.add(decodeHtml(m[1].trim()));
            for (const m of src.matchAll(HTML_ATTR)) out.add(decodeHtml(m[1]));
        }
    }
    out.delete("");
    return [...out].sort();
}

/** The slots of a text ({0}, {1|a|b}…), to compare a French text with its English. */
export function slots(s) {
    return [...new Set([...s.matchAll(/\{(\d+)(?:\|[^{}]*)?\}/g)].map((m) => m[1]))].sort().join(",");
}

/**
 * The site's dictionary: each text of the site with its English from the game's dictionary (`strings` of
 * data/i18n/en.json). `missing`: texts without English; `badSlots`: English whose slots differ.
 */
export function siteDictionary(texts, strings) {
    const dict = {};
    const missing = [];
    const badSlots = [];
    for (const fr of texts) {
        const en = strings[fr];
        if (typeof en !== "string" || !en.trim()) missing.push(fr);
        else if (slots(fr) !== slots(en)) badSlots.push(fr);
        else dict[fr] = en;
    }
    return { dict, missing, badSlots };
}

/**
 * The game's short names (folders, enemies, levels, bosses, planets…), for the names the asset manifest gives in
 * French: texts of at most 40 characters starting with a capital, without a slot, a line break or a sentence's
 * end, whose English differs.
 */
export function namesDictionary(strings) {
    const out = {};
    for (const [fr, en] of Object.entries(strings)) {
        if (typeof en !== "string" || en === fr || !en.trim()) continue;
        if (fr.length > 40 || /[{}\n|]/.test(fr) || /[.!?:;…]$/.test(fr)) continue;
        if (!/^[A-ZÀ-ÖØ-Þ0-9]/.test(fr)) continue;
        out[fr] = en;
    }
    return out;
}

/** A dictionary as written in server/site/ (sorted keys, two spaces, final line break). */
export function serialize(dict) {
    const sorted = Object.fromEntries(Object.keys(dict).sort().map((k) => [k, dict[k]]));
    return JSON.stringify(sorted, null, 2) + "\n";
}
