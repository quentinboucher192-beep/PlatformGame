/// <reference types="vite/client" />
// The site de gestion's English (docs/online/SITE.md): every French text of server/site/ — t("…"), N_("…"),
// data-t — must have its English in data/i18n/en.json, with the same slots ({0}, {1}…). The site's
// dictionaries are written from it by scripts/site-i18n.mjs (Wrangler's build step) with the same functions.
import { describe, expect, it } from "vitest";
import en from "../../data/i18n/en.json";
import { namesDictionary, serialize, siteDictionary, siteStrings, slots } from "../scripts/site-i18n-lib.mjs";
import { CHECK_TEXTS } from "../src/pngCheck";

const files: Record<string, string> = Object.fromEntries(
    Object.entries(import.meta.glob("../site/*.{js,html}", { query: "?raw", import: "default", eager: true }) as Record<string, string>).map(
        ([path, text]) => [path.replace("../site/", ""), text],
    ),
);
const strings = (en as { strings: Record<string, string> }).strings;

describe("site de gestion : anglais", () => {
    it("trouve les textes du site", () => {
        expect(Object.keys(files)).toEqual(expect.arrayContaining(["index.html", "app.js", "assets.js", "fiche.js", "anim.js", "journal.js", "status.js", "i18n.js", "api.js"]));
        const texts = siteStrings(files);
        expect(texts.length).toBeGreaterThan(100);
        // t("…") in the scripts, data-t and data-t-aria-label in the page.
        expect(texts).toEqual(expect.arrayContaining(["Télécharger le dossier (.zip)", "site|Déconnexion", "Aller au contenu", "Sections du site"]));
    });

    it("chaque texte du site a son anglais dans data/i18n/en.json, avec les mêmes emplacements", () => {
        const { dict, missing, badSlots } = siteDictionary(siteStrings(files), strings);
        expect(missing, "textes du site sans anglais : les ajouter à data/i18n/en.json").toEqual([]);
        expect(badSlots, "anglais dont les emplacements {0}… diffèrent du français").toEqual([]);
        expect(dict["site|Déconnexion"]).toBe("Log out");
        expect(slots("Afficher plus ({0} de {1})")).toBe(slots(dict["Afficher plus ({0} de {1})"] ?? ""));
    });

    it("2.149 : chaque vérification d'un PNG importé (le texte du serveur) est connue du site, qui la traduit", () => {
        const texts = new Set(siteStrings(files));
        const unknown = Object.values(CHECK_TEXTS).filter((template) => !texts.has(template));
        expect(unknown, "modèles de server/src/pngCheck.ts absents de server/site/fiche.js (CHECK_TEMPLATES)").toEqual([]);
    });

    it("les noms du jeu (dossiers, joueurs) se traduisent avec le même dictionnaire", () => {
        const names = namesDictionary(strings);
        expect(Object.keys(names).length).toBeGreaterThan(100);
        for (const [fr, english] of Object.entries(names)) {
            expect(fr.length).toBeLessThanOrEqual(40);
            expect(english).not.toBe(fr);
            expect(fr).not.toMatch(/[{}|\n]/);
        }
        // Deterministic output: same input, same file.
        expect(serialize(names)).toBe(serialize(namesDictionary({ ...strings })));
    });
});
