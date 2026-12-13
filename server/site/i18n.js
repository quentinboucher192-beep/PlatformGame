// Languages of the site: French (the source, written in the code), English from a dictionary made from the
// game's data/i18n/en.json by server/scripts/site-i18n.mjs (i18n.en.json: the site's own texts; names.en.json:
// the game's short names, for the folders and users the manifest gives in French). English when the browser
// prefers it, or when chosen with the FR/EN button (remembered in this browser).
//
// Every French text of the site goes through t("…") (or N_("…") where it is only listed) so that the script
// and tools/i18n/extract.py find it; t("{0} assets", n) fills its slots, and an English text may choose its
// word by the number of a slot: "{0} {0|asset|assets}". "site|Déconnexion" is a text with a context: shown
// « Déconnexion » in French, its own English.

const STORE = "cosmic-site:lang";
let lang = "fr";
let dict = {};
let names = {};

/** The language in use: "fr" or "en". */
export const language = () => lang;

function stored() {
    try {
        const v = localStorage.getItem(STORE);
        return v === "fr" || v === "en" ? v : null;
    } catch {
        return null;
    }
}

function preferred() {
    for (const l of navigator.languages ?? [navigator.language ?? "fr"]) {
        const code = String(l).toLowerCase();
        if (code.startsWith("fr")) return "fr";
        if (code.startsWith("en")) return "en";
    }
    return "fr";
}

async function loadJson(file) {
    try {
        const r = await fetch(file, { cache: "no-cache" });
        if (r.ok) return await r.json();
    } catch {
        // The texts stay in French.
    }
    return {};
}

/** Chooses the language (stored choice, else the browser's) and loads its dictionaries. */
export async function initI18n() {
    lang = stored() ?? preferred();
    if (lang === "en") [dict, names] = await Promise.all([loadJson("i18n.en.json"), loadJson("names.en.json")]);
    document.documentElement.lang = lang;
}

/** Changes the language (kept in this browser) and reloads the page. */
export function switchLanguage() {
    try {
        localStorage.setItem(STORE, lang === "fr" ? "en" : "fr");
    } catch {
        // Not kept: the choice still applies once.
        lang = lang === "fr" ? "en" : "fr";
    }
    location.reload();
}

/** Marks a text for translation without translating it (a table of labels). */
export const N_ = (s) => s;

const CONTEXT = /^[a-zà-ÿ]+\|/;

/** The text `fr` in the language in use, its slots {0}, {1}… filled with `args`. */
export function t(fr, ...args) {
    let s = lang === "en" ? (dict[fr] ?? fr) : fr;
    if (CONTEXT.test(s)) s = s.slice(s.indexOf("|") + 1);
    return s.replace(/\{(\d+)(?:\|([^|{}]*)\|([^|{}]*))?\}/g, (_m, i, one, many) => {
        const v = args[Number(i)];
        if (one !== undefined) return Number(v) === 1 ? one : many;
        return v === undefined ? "" : typeof v === "number" ? num(v) : String(v);
    });
}

/**
 * A name of the game (a folder, an enemy, a level…) as the manifest gives it, in French: its English when the
 * game's dictionary has it, else as it is (a proper name stays one). « A · B » is translated part by part.
 */
export function tn(name) {
    if (lang !== "en" || !name) return name;
    if (names[name]) return names[name];
    if (dict[name]) return dict[name];
    if (name.includes(" · ")) return name.split(" · ").map(tn).join(" · ");
    return name;
}

/** A number written the way of the language (12 345 / 12,345). */
export function num(n, digits = 0) {
    return new Intl.NumberFormat(lang === "en" ? "en-GB" : "fr-FR", { maximumFractionDigits: digits, minimumFractionDigits: 0 }).format(n);
}

/** A size in bytes, in kilo-, mega- or gigabytes. */
export function bytes(n) {
    if (n < 1024) return n === 1 ? t("{0} octet", n) : t("{0} octets", n);
    if (n < 1024 * 1024) return t("{0} Ko", num(n / 1024, 1));
    if (n < 1024 * 1024 * 1024) return t("{0} Mo", num(n / (1024 * 1024), 1));
    return t("{0} Go", num(n / (1024 * 1024 * 1024), 2));
}

/** A date and time (this browser's time zone). */
export function when(iso) {
    const d = new Date(iso);
    if (Number.isNaN(d.getTime())) return "—";
    return new Intl.DateTimeFormat(lang === "en" ? "en-GB" : "fr-FR", { dateStyle: "medium", timeStyle: "short" }).format(d);
}

/** The static texts of the page (data-t: its text; data-t-aria-label, data-t-title, data-t-placeholder: those attributes). */
export function translatePage(root = document) {
    for (const el of root.querySelectorAll("[data-t]")) {
        el.dataset.fr ??= el.textContent;
        el.textContent = t(el.dataset.fr);
    }
    for (const attr of ["aria-label", "title", "placeholder"])
        for (const el of root.querySelectorAll(`[data-t-${attr}]`)) el.setAttribute(attr, t(el.getAttribute(`data-t-${attr}`)));
}
